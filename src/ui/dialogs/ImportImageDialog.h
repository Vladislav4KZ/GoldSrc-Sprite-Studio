#pragma once

#include "../../core/palette/ColorQuantizer.h"
#include "../../core/sprite/SpriteData.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QGroupBox>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <vector>

namespace gss {

class ImportImageDialog : public QDialog {
    Q_OBJECT
public:
    enum class ImportMode {
        Files = 0,
        SpriteSheet = 1
    };

    ImportImageDialog(ImportMode mode,
                      const SpriteData* currentSprite,
                      QWidget* parent = nullptr);

    void setInitialFiles(const QStringList& files);

    bool createNewSprite() const;
    SpriteType spriteType() const;
    SpriteTexFormat targetTexFormat() const;
    std::vector<SpriteSubFrame> importedFrames() const { return m_convertedFrames; }
    std::array<RgbColor, 256> importedPalette() const { return m_convertedPalette; }
    bool shouldReplacePalette() const;

private slots:
    void browseFiles();
    void browseCustomPalette();
    void pickChromaColor();
    void updateSourceList();
    void updatePreviewAndConvert();

private:
    std::vector<QImage> extractSourceImages() const;
    QuantizeOptions buildQuantizeOptions() const;

    ImportMode m_mode;
    const SpriteData* m_currentSprite = nullptr;

    QStringList m_filePaths;
    QList<QImage> m_loadedImages;
    std::array<RgbColor, 256> m_customPalette{};
    bool m_hasLoadedCustomPal = false;
    QColor m_chromaColor = QColor(0, 0, 255);

    // Controls
    QPushButton* m_browseBtn = nullptr;
    QListWidget* m_fileList = nullptr;

    QRadioButton* m_targetNewSpriteRadio = nullptr;
    QRadioButton* m_targetAppendRadio = nullptr;
    QComboBox* m_spriteTypeCombo = nullptr;
    QComboBox* m_texFormatCombo = nullptr;

    // Sheet slicing
    QGroupBox* m_sheetGroup = nullptr;
    QSpinBox* m_rowsSpin = nullptr;
    QSpinBox* m_colsSpin = nullptr;
    QSpinBox* m_cellWSpin = nullptr;
    QSpinBox* m_cellHSpin = nullptr;
    QSpinBox* m_offXSpin = nullptr;
    QSpinBox* m_offYSpin = nullptr;
    QSpinBox* m_spaceXSpin = nullptr;
    QSpinBox* m_spaceYSpin = nullptr;
    QCheckBox* m_skipEmptyCheck = nullptr;

    // Palette & quantization
    QComboBox* m_palModeCombo = nullptr;
    QPushButton* m_loadPalBtn = nullptr;
    QComboBox* m_ditherCombo = nullptr;
    QSpinBox* m_alphaThreshSpin = nullptr;
    QCheckBox* m_chromaCheck = nullptr;
    QPushButton* m_chromaBtn = nullptr;

    // Frame origin & timing
    QComboBox* m_originPresetCombo = nullptr;
    QSpinBox* m_originXSpin = nullptr;
    QSpinBox* m_originYSpin = nullptr;
    QDoubleSpinBox* m_intervalSpin = nullptr;

    // Previews
    QLabel* m_origPreview = nullptr;
    QLabel* m_convPreview = nullptr;
    QLabel* m_summaryLabel = nullptr;

    // Result
    std::vector<SpriteSubFrame> m_convertedFrames;
    std::array<RgbColor, 256> m_convertedPalette{};
};

} // namespace gss
