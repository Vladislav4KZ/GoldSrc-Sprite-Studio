#pragma once

#include "../../core/sprite/SprTypes.h"

#include <QComboBox>
#include <QDialog>
#include <QSpinBox>

namespace gss {

class NewSpriteDialog : public QDialog {
    Q_OBJECT
public:
    explicit NewSpriteDialog(QWidget* parent = nullptr);

    int spriteWidth() const;
    int spriteHeight() const;
    int initialFrames() const;
    SpriteType spriteType() const;
    SpriteTexFormat texFormat() const;

private:
    QSpinBox* m_widthSpin = nullptr;
    QSpinBox* m_heightSpin = nullptr;
    QSpinBox* m_framesSpin = nullptr;
    QComboBox* m_typeCombo = nullptr;
    QComboBox* m_texCombo = nullptr;
};

} // namespace gss
