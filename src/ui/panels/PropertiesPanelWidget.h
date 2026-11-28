#pragma once

#include "../../core/document/SpriteDocument.h"

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QWidget>

namespace gss {

class PropertiesPanelWidget : public QWidget {
    Q_OBJECT
public:
    explicit PropertiesPanelWidget(QWidget* parent = nullptr);

    void setDocument(SpriteDocument* doc);
    void retranslateUi();

private slots:
    void refreshFromDocument();
    void applySpriteChanges();
    void applyFrameChanges();

private:
    QPointer<SpriteDocument> m_doc;
    bool m_updating = false;

    // Sprite group
    QGroupBox* m_spriteGroup = nullptr;
    QLabel* m_typeLabel = nullptr;
    QComboBox* m_typeCombo = nullptr;
    QLabel* m_texLabel = nullptr;
    QComboBox* m_texCombo = nullptr;
    QLabel* m_syncLabel = nullptr;
    QComboBox* m_syncCombo = nullptr;
    QLabel* m_radiusLabel = nullptr;
    QDoubleSpinBox* m_radiusSpin = nullptr;
    QLabel* m_beamLabel = nullptr;
    QDoubleSpinBox* m_beamSpin = nullptr;
    QLabel* m_maxSizeLabel = nullptr;
    QSpinBox* m_maxWSpin = nullptr;
    QSpinBox* m_maxHSpin = nullptr;
    QLabel* m_frameCountLabel = nullptr;
    QLabel* m_frameCountVal = nullptr;
    QPushButton* m_recalcBtn = nullptr;

    // Frame group
    QGroupBox* m_frameGroup = nullptr;
    QLabel* m_frameSizeLabel = nullptr;
    QLabel* m_frameSizeVal = nullptr;
    QLabel* m_originXLabel = nullptr;
    QSpinBox* m_originXSpin = nullptr;
    QLabel* m_originYLabel = nullptr;
    QSpinBox* m_originYSpin = nullptr;
    QLabel* m_intervalLabel = nullptr;
    QDoubleSpinBox* m_intervalSpin = nullptr;
    QLabel* m_groupInfoLabel = nullptr;
    QLabel* m_groupInfoVal = nullptr;
    QPushButton* m_centerOriginBtn = nullptr;
};

} // namespace gss
