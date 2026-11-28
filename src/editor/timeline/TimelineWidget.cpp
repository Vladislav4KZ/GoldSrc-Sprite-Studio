#include "TimelineWidget.h"
#include "../../core/sprite/SpriteRenderer.h"
#include "../../localization/TranslationManager.h"
#include "../../ui/widgets/IconHelper.h"

#include <QAbstractItemView>
#include <QHBoxLayout>
#include <QPixmap>
#include <QVBoxLayout>

namespace gss {

TimelineWidget::TimelineWidget(AnimationController* anim, QWidget* parent)
    : QWidget(parent),
      m_anim(anim) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(6, 4, 6, 4);
    rootLayout->setSpacing(4);

    // Controls bar
    auto* ctrlLayout = new QHBoxLayout();
    ctrlLayout->setSpacing(4);

    m_firstBtn = new QToolButton(this);
    m_prevBtn = new QToolButton(this);
    m_playPauseBtn = new QToolButton(this);
    m_stopBtn = new QToolButton(this);
    m_nextBtn = new QToolButton(this);
    m_lastBtn = new QToolButton(this);
    m_loopBtn = new QToolButton(this);
    m_loopBtn->setCheckable(true);
    m_loopBtn->setChecked(m_anim ? m_anim->isLooping() : true);

    for (auto* btn : {m_firstBtn, m_prevBtn, m_playPauseBtn, m_stopBtn, m_nextBtn, m_lastBtn, m_loopBtn}) {
        btn->setAutoRaise(true);
        btn->setIconSize(QSize(16, 16));
        ctrlLayout->addWidget(btn);
    }

    ctrlLayout->addSpacing(8);

    m_fpsLabel = new QLabel(this);
    m_fpsSpin = new QDoubleSpinBox(this);
    m_fpsSpin->setRange(0.5, 120.0);
    m_fpsSpin->setDecimals(1);
    m_fpsSpin->setSingleStep(1.0);
    m_fpsSpin->setValue(m_anim ? m_anim->fps() : 10.0);
    m_fpsSpin->setFixedWidth(72);

    m_intervalsCheck = new QCheckBox(this);

    ctrlLayout->addWidget(m_fpsLabel);
    ctrlLayout->addWidget(m_fpsSpin);
    ctrlLayout->addSpacing(6);
    ctrlLayout->addWidget(m_intervalsCheck);
    ctrlLayout->addStretch();

    m_frameCounterLabel = new QLabel(this);
    m_durationLabel = new QLabel(this);
    ctrlLayout->addWidget(m_frameCounterLabel);
    ctrlLayout->addSpacing(12);
    ctrlLayout->addWidget(m_durationLabel);

    rootLayout->addLayout(ctrlLayout);

    // Horizontal frame strip
    m_strip = new QListWidget(this);
    m_strip->setViewMode(QListWidget::IconMode);
    m_strip->setFlow(QListWidget::LeftToRight);
    m_strip->setWrapping(false);
    m_strip->setMovement(QListView::Snap);
    m_strip->setDragDropMode(QAbstractItemView::InternalMove);
    m_strip->setDefaultDropAction(Qt::MoveAction);
    m_strip->setIconSize(QSize(48, 48));
    m_strip->setGridSize(QSize(66, 72));
    m_strip->setResizeMode(QListView::Adjust);
    m_strip->setSelectionMode(QAbstractItemView::SingleSelection);
    m_strip->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_strip->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_strip->setMinimumHeight(86);
    m_strip->setMaximumHeight(112);

    rootLayout->addWidget(m_strip, 1);

    // Connections
    if (m_anim) {
        connect(m_firstBtn, &QToolButton::clicked, m_anim, &AnimationController::firstFrame);
        connect(m_prevBtn, &QToolButton::clicked, m_anim, &AnimationController::prevFrame);
        connect(m_playPauseBtn, &QToolButton::clicked, m_anim, &AnimationController::togglePlayPause);
        connect(m_stopBtn, &QToolButton::clicked, m_anim, &AnimationController::stop);
        connect(m_nextBtn, &QToolButton::clicked, m_anim, &AnimationController::nextFrame);
        connect(m_lastBtn, &QToolButton::clicked, m_anim, &AnimationController::lastFrame);
        connect(m_loopBtn, &QToolButton::toggled, m_anim, &AnimationController::setLooping);
        connect(m_fpsSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), m_anim, &AnimationController::setFps);
        connect(m_intervalsCheck, &QCheckBox::toggled, m_anim, &AnimationController::setUseFrameIntervals);

        connect(m_anim, &AnimationController::playingChanged, this, [this](bool playing) {
            m_playPauseBtn->setIcon(IconHelper::icon(playing ? QStringLiteral("pause") : QStringLiteral("play"), this));
            m_playPauseBtn->setToolTip(trKey(playing ? QStringLiteral("anim.pause") : QStringLiteral("anim.play")));
        });
        connect(m_anim, &AnimationController::fpsChanged, this, [this](double fps) {
            if (!qFuzzyCompare(m_fpsSpin->value(), fps)) {
                m_fpsSpin->setValue(fps);
            }
            updateDurationLabel();
        });
        connect(m_anim, &AnimationController::useFrameIntervalsChanged, this, [this](bool enabled) {
            m_fpsSpin->setEnabled(!enabled);
            updateDurationLabel();
        });
    }

    connect(m_strip, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_updating || !m_doc || row < 0) return;
        m_doc->setCurrentFrameIndex(row);
    });

    connect(m_strip->model(), &QAbstractItemModel::rowsMoved, this,
            [this](const QModelIndex&, int start, int, const QModelIndex&, int destinationRow) {
        if (m_updating || !m_doc) return;
        const int target = (destinationRow > start) ? (destinationRow - 1) : destinationRow;
        m_doc->moveFrame(start, target);
    });

    retranslateUi();
}

void TimelineWidget::setDocument(SpriteDocument* doc) {
    if (m_doc == doc) return;
    if (m_doc) {
        disconnect(m_doc, nullptr, this, nullptr);
    }
    m_doc = doc;
    if (m_doc) {
        connect(m_doc, &SpriteDocument::frameListChanged, this, &TimelineWidget::rebuildFrames);
        connect(m_doc, &SpriteDocument::framePixelsChanged, this, [this](int idx) {
            if (!m_doc || idx < 0 || idx >= m_strip->count()) return;
            QImage thumb = m_doc->renderFrameThumbnail(idx, 48);
            if (!thumb.isNull()) {
                m_strip->item(idx)->setIcon(QIcon(QPixmap::fromImage(thumb)));
            }
        });
        connect(m_doc, &SpriteDocument::paletteChanged, this, &TimelineWidget::rebuildFrames);
        connect(m_doc, &SpriteDocument::metadataChanged, this, &TimelineWidget::updateDurationLabel);
        connect(m_doc, &SpriteDocument::currentFrameChanged, this, &TimelineWidget::syncCurrentFrame);
    }
    rebuildFrames();
}

void TimelineWidget::rebuildFrames() {
    m_updating = true;
    m_strip->clear();

    if (m_doc) {
        const auto& sprite = m_doc->sprite();
        const int total = sprite.totalDisplayFrames();
        for (int i = 0; i < total; ++i) {
            int ei = 0, si = 0;
            sprite.locateFlatFrame(i, ei, si);
            const auto& entry = sprite.frames[ei];
            const auto& sub = entry.subFrames[si];

            QImage thumb = m_doc->renderFrameThumbnail(i, 48);
            QString label = QStringLiteral("#%1").arg(i + 1);
            if (entry.isGroup()) {
                label += QStringLiteral(" (G%1)").arg(ei + 1);
            }
            auto* item = new QListWidgetItem(QIcon(QPixmap::fromImage(thumb)), label);
            item->setToolTip(QStringLiteral("%1 | %2x%3 | %4 s")
                                 .arg(label)
                                 .arg(sub.width)
                                 .arg(sub.height)
                                 .arg(sprite.displayFrameDuration(i), 0, 'f', 3));
            m_strip->addItem(item);
        }
        syncCurrentFrame(m_doc->currentFrameIndex());
    }
    updateDurationLabel();
    m_updating = false;
}

void TimelineWidget::syncCurrentFrame(int flatIndex) {
    m_updating = true;
    if (flatIndex >= 0 && flatIndex < m_strip->count()) {
        m_strip->setCurrentRow(flatIndex);
    }
    const int total = m_doc ? m_doc->frameCount() : 0;
    m_frameCounterLabel->setText(
        QStringLiteral("%1: %2 / %3")
            .arg(trKey(QStringLiteral("timeline.frame")))
            .arg(total > 0 ? flatIndex + 1 : 0)
            .arg(total));
    m_updating = false;
}

void TimelineWidget::updateDurationLabel() {
    const double dur = m_anim ? m_anim->totalDurationSeconds() : 0.0;
    m_durationLabel->setText(
        QStringLiteral("%1: %2 s")
            .arg(trKey(QStringLiteral("timeline.duration")))
            .arg(dur, 0, 'f', 2));
}

void TimelineWidget::retranslateUi() {
    m_firstBtn->setIcon(IconHelper::icon(QStringLiteral("first"), this));
    m_prevBtn->setIcon(IconHelper::icon(QStringLiteral("prev"), this));
    m_playPauseBtn->setIcon(IconHelper::icon(
        (m_anim && m_anim->isPlaying()) ? QStringLiteral("pause") : QStringLiteral("play"), this));
    m_stopBtn->setIcon(IconHelper::icon(QStringLiteral("stop"), this));
    m_nextBtn->setIcon(IconHelper::icon(QStringLiteral("next"), this));
    m_lastBtn->setIcon(IconHelper::icon(QStringLiteral("last"), this));
    m_loopBtn->setIcon(IconHelper::icon(QStringLiteral("loop"), this));

    m_firstBtn->setToolTip(trKey(QStringLiteral("anim.first")));
    m_prevBtn->setToolTip(trKey(QStringLiteral("anim.prev")));
    m_playPauseBtn->setToolTip(trKey(
        (m_anim && m_anim->isPlaying()) ? QStringLiteral("anim.pause") : QStringLiteral("anim.play")));
    m_stopBtn->setToolTip(trKey(QStringLiteral("anim.stop")));
    m_nextBtn->setToolTip(trKey(QStringLiteral("anim.next")));
    m_lastBtn->setToolTip(trKey(QStringLiteral("anim.last")));
    m_loopBtn->setToolTip(trKey(QStringLiteral("anim.loop")));

    m_fpsLabel->setText(trKey(QStringLiteral("timeline.fps")));
    m_intervalsCheck->setText(trKey(QStringLiteral("timeline.use_intervals")));
    syncCurrentFrame(m_doc ? m_doc->currentFrameIndex() : 0);
    updateDurationLabel();
}

} // namespace gss
