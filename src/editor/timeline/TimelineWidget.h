#pragma once

#include "../../core/animation/AnimationController.h"
#include "../../core/document/SpriteDocument.h"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPointer>
#include <QToolButton>
#include <QWidget>

namespace gss {

class TimelineWidget : public QWidget {
    Q_OBJECT
public:
    explicit TimelineWidget(AnimationController* anim, QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    void retranslateUi();

private slots:
    void rebuildFrames();
    void syncCurrentFrame(int flatIndex);
    void updateDurationLabel();

private:
    QPointer<AnimationController> m_anim;
    QPointer<SpriteDocument> m_doc;

    QToolButton* m_firstBtn = nullptr;
    QToolButton* m_prevBtn = nullptr;
    QToolButton* m_playPauseBtn = nullptr;
    QToolButton* m_stopBtn = nullptr;
    QToolButton* m_nextBtn = nullptr;
    QToolButton* m_lastBtn = nullptr;
    QToolButton* m_loopBtn = nullptr;

    QLabel* m_fpsLabel = nullptr;
    QDoubleSpinBox* m_fpsSpin = nullptr;
    QCheckBox* m_intervalsCheck = nullptr;
    QLabel* m_frameCounterLabel = nullptr;
    QLabel* m_durationLabel = nullptr;

    QListWidget* m_strip = nullptr;
    bool m_updating = false;
};

} // namespace gss
