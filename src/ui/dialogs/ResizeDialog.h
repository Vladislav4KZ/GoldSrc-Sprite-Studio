#pragma once

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QSpinBox>

namespace gss {

class ResizeDialog : public QDialog {
    Q_OBJECT
public:
    enum class Mode {
        Canvas,
        ScaleImage
    };

    ResizeDialog(Mode mode, int currentWidth, int currentHeight, QWidget* parent = nullptr);

    int targetWidth() const;
    int targetHeight() const;
    int anchorXOffset(int oldWidth) const;
    int anchorYOffset(int oldHeight) const;
    bool smoothScaling() const;

private:
    Mode m_mode;
    QSpinBox* m_wSpin = nullptr;
    QSpinBox* m_hSpin = nullptr;
    QCheckBox* m_aspectCheck = nullptr;
    QComboBox* m_anchorCombo = nullptr;
    QCheckBox* m_smoothCheck = nullptr;
    double m_aspectRatio = 1.0;
    bool m_updating = false;
};

} // namespace gss
