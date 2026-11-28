#include "ResizeDialog.h"
#include "../../localization/TranslationManager.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace gss {

ResizeDialog::ResizeDialog(Mode mode, int currentWidth, int currentHeight, QWidget* parent)
    : QDialog(parent),
      m_mode(mode),
      m_aspectRatio(currentHeight > 0 ? static_cast<double>(currentWidth) / currentHeight : 1.0) {
    setWindowTitle(mode == Mode::Canvas
                       ? trKey(QStringLiteral("dialog.resize_canvas.title"))
                       : trKey(QStringLiteral("dialog.resize_image.title")));
    setMinimumWidth(320);

    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout();

    m_wSpin = new QSpinBox(this);
    m_wSpin->setRange(1, 4096);
    m_wSpin->setValue(currentWidth);

    m_hSpin = new QSpinBox(this);
    m_hSpin->setRange(1, 4096);
    m_hSpin->setValue(currentHeight);

    m_aspectCheck = new QCheckBox(trKey(QStringLiteral("dialog.resize.keep_aspect")), this);
    m_aspectCheck->setChecked(mode == Mode::ScaleImage);

    form->addRow(trKey(QStringLiteral("dialog.new_sprite.width")), m_wSpin);
    form->addRow(trKey(QStringLiteral("dialog.new_sprite.height")), m_hSpin);
    form->addRow(QString(), m_aspectCheck);

    if (mode == Mode::Canvas) {
        m_anchorCombo = new QComboBox(this);
        m_anchorCombo->addItem(trKey(QStringLiteral("dialog.resize.center")), 0);
        m_anchorCombo->addItem(trKey(QStringLiteral("dialog.resize.top_left")), 1);
        form->addRow(trKey(QStringLiteral("dialog.resize.anchor")), m_anchorCombo);
    } else {
        m_smoothCheck = new QCheckBox(trKey(QStringLiteral("dialog.resize.smooth")), this);
        m_smoothCheck->setChecked(false);
        form->addRow(QString(), m_smoothCheck);
    }

    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    connect(m_wSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int w) {
        if (m_updating || !m_aspectCheck->isChecked()) return;
        m_updating = true;
        m_hSpin->setValue(std::max(1, static_cast<int>(std::lround(w / m_aspectRatio))));
        m_updating = false;
    });
    connect(m_hSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int h) {
        if (m_updating || !m_aspectCheck->isChecked()) return;
        m_updating = true;
        m_wSpin->setValue(std::max(1, static_cast<int>(std::lround(h * m_aspectRatio))));
        m_updating = false;
    });
}

int ResizeDialog::targetWidth() const { return m_wSpin->value(); }
int ResizeDialog::targetHeight() const { return m_hSpin->value(); }

int ResizeDialog::anchorXOffset(int oldWidth) const {
    if (!m_anchorCombo || m_anchorCombo->currentData().toInt() == 1) return 0;
    return (m_wSpin->value() - oldWidth) / 2;
}

int ResizeDialog::anchorYOffset(int oldHeight) const {
    if (!m_anchorCombo || m_anchorCombo->currentData().toInt() == 1) return 0;
    return (m_hSpin->value() - oldHeight) / 2;
}

bool ResizeDialog::smoothScaling() const {
    return m_smoothCheck && m_smoothCheck->isChecked();
}

} // namespace gss
