#include "ImportImageDialog.h"
#include "../../core/palette/PaletteUtils.h"
#include "../../core/sprite/SpriteRenderer.h"
#include "../../io/image/ImageIO.h"
#include "../../localization/TranslationManager.h"

#include <QColorDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QVBoxLayout>
#include <algorithm>

namespace gss {

ImportImageDialog::ImportImageDialog(ImportMode mode,
                                     const SpriteData* currentSprite,
                                     QWidget* parent)
    : QDialog(parent),
      m_mode(mode),
      m_currentSprite(currentSprite) {
    setWindowTitle(mode == ImportMode::SpriteSheet
                       ? trKey(QStringLiteral("dialog.import_sheet.title"))
                       : trKey(QStringLiteral("dialog.import_images.title")));
    setMinimumSize(820, 560);
    m_customPalette = currentSprite ? currentSprite->palette : PaletteUtils::createDefaultPalette();

    auto* root = new QVBoxLayout(this);
    auto* mainSplit = new QHBoxLayout();
    mainSplit->setSpacing(12);

    // Left column: files + sheet + conversion options
    auto* leftCol = new QVBoxLayout();

    auto* srcGroup = new QGroupBox(trKey(QStringLiteral("import.source_files")), this);
    auto* srcLayout = new QVBoxLayout(srcGroup);
    m_browseBtn = new QPushButton(trKey(QStringLiteral("import.browse_files")), srcGroup);
    m_fileList = new QListWidget(srcGroup);
    m_fileList->setMaximumHeight(95);
    srcLayout->addWidget(m_browseBtn);
    srcLayout->addWidget(m_fileList);
    leftCol->addWidget(srcGroup);

    // Sheet options
    m_sheetGroup = new QGroupBox(trKey(QStringLiteral("import.sheet_options")), this);
    auto* sheetGrid = new QFormLayout(m_sheetGroup);
    auto* rcRow = new QHBoxLayout();
    m_rowsSpin = new QSpinBox(m_sheetGroup);
    m_rowsSpin->setRange(1, 256);
    m_rowsSpin->setValue(1);
    m_colsSpin = new QSpinBox(m_sheetGroup);
    m_colsSpin->setRange(1, 256);
    m_colsSpin->setValue(4);
    rcRow->addWidget(new QLabel(trKey(QStringLiteral("import.rows")), m_sheetGroup));
    rcRow->addWidget(m_rowsSpin);
    rcRow->addWidget(new QLabel(trKey(QStringLiteral("import.columns")), m_sheetGroup));
    rcRow->addWidget(m_colsSpin);

    auto* cellRow = new QHBoxLayout();
    m_cellWSpin = new QSpinBox(m_sheetGroup);
    m_cellWSpin->setRange(0, 2048);
    m_cellWSpin->setSpecialValueText(trKey(QStringLiteral("import.auto")));
    m_cellHSpin = new QSpinBox(m_sheetGroup);
    m_cellHSpin->setRange(0, 2048);
    m_cellHSpin->setSpecialValueText(trKey(QStringLiteral("import.auto")));
    cellRow->addWidget(m_cellWSpin);
    cellRow->addWidget(new QLabel(QStringLiteral("x"), m_sheetGroup));
    cellRow->addWidget(m_cellHSpin);

    auto* offRow = new QHBoxLayout();
    m_offXSpin = new QSpinBox(m_sheetGroup);
    m_offXSpin->setRange(0, 2048);
    m_offYSpin = new QSpinBox(m_sheetGroup);
    m_offYSpin->setRange(0, 2048);
    offRow->addWidget(m_offXSpin);
    offRow->addWidget(m_offYSpin);

    auto* spRow = new QHBoxLayout();
    m_spaceXSpin = new QSpinBox(m_sheetGroup);
    m_spaceXSpin->setRange(0, 512);
    m_spaceYSpin = new QSpinBox(m_sheetGroup);
    m_spaceYSpin->setRange(0, 512);
    spRow->addWidget(m_spaceXSpin);
    spRow->addWidget(m_spaceYSpin);

    m_skipEmptyCheck = new QCheckBox(trKey(QStringLiteral("import.skip_empty")), m_sheetGroup);
    m_skipEmptyCheck->setChecked(true);

    sheetGrid->addRow(trKey(QStringLiteral("import.grid")), rcRow);
    sheetGrid->addRow(trKey(QStringLiteral("import.cell_size")), cellRow);
    sheetGrid->addRow(trKey(QStringLiteral("import.offset")), offRow);
    sheetGrid->addRow(trKey(QStringLiteral("import.spacing")), spRow);
    sheetGrid->addRow(QString(), m_skipEmptyCheck);
    m_sheetGroup->setVisible(m_mode == ImportMode::SpriteSheet);
    leftCol->addWidget(m_sheetGroup);

    // Target & format
    auto* targetGroup = new QGroupBox(trKey(QStringLiteral("import.target_settings")), this);
    auto* tForm = new QFormLayout(targetGroup);

    auto* destRow = new QHBoxLayout();
    m_targetNewSpriteRadio = new QRadioButton(trKey(QStringLiteral("import.as_new_sprite")), targetGroup);
    m_targetAppendRadio = new QRadioButton(trKey(QStringLiteral("import.append_frames")), targetGroup);
    if (m_currentSprite) {
        m_targetAppendRadio->setChecked(true);
    } else {
        m_targetNewSpriteRadio->setChecked(true);
        m_targetAppendRadio->setEnabled(false);
    }
    destRow->addWidget(m_targetNewSpriteRadio);
    destRow->addWidget(m_targetAppendRadio);

    m_spriteTypeCombo = new QComboBox(targetGroup);
    m_spriteTypeCombo->addItem(QStringLiteral("VP Parallel Upright (0)"), static_cast<int>(SpriteType::VpParallelUpright));
    m_spriteTypeCombo->addItem(QStringLiteral("Facing Upright (1)"), static_cast<int>(SpriteType::FacingUpright));
    m_spriteTypeCombo->addItem(QStringLiteral("VP Parallel (2)"), static_cast<int>(SpriteType::VpParallel));
    m_spriteTypeCombo->addItem(QStringLiteral("Oriented (3)"), static_cast<int>(SpriteType::Oriented));
    m_spriteTypeCombo->addItem(QStringLiteral("VP Parallel Oriented (4)"), static_cast<int>(SpriteType::VpParallelOriented));
    m_spriteTypeCombo->setCurrentIndex(2);

    m_texFormatCombo = new QComboBox(targetGroup);
    m_texFormatCombo->addItem(QStringLiteral("Normal (0)"), static_cast<int>(SpriteTexFormat::Normal));
    m_texFormatCombo->addItem(QStringLiteral("Additive (1)"), static_cast<int>(SpriteTexFormat::Additive));
    m_texFormatCombo->addItem(QStringLiteral("IndexAlpha (2)"), static_cast<int>(SpriteTexFormat::IndexAlpha));
    m_texFormatCombo->addItem(QStringLiteral("AlphaTest (3)"), static_cast<int>(SpriteTexFormat::AlphaTest));
    m_texFormatCombo->setCurrentIndex(
        m_currentSprite ? static_cast<int>(m_currentSprite->texFormat) : 3);

    tForm->addRow(trKey(QStringLiteral("import.destination")), destRow);
    tForm->addRow(trKey(QStringLiteral("prop.sprite_type")), m_spriteTypeCombo);
    tForm->addRow(trKey(QStringLiteral("prop.tex_format")), m_texFormatCombo);
    leftCol->addWidget(targetGroup);

    // Palette & Dithering
    auto* palGroup = new QGroupBox(trKey(QStringLiteral("import.quantization")), this);
    auto* pForm = new QFormLayout(palGroup);

    auto* palRow = new QHBoxLayout();
    m_palModeCombo = new QComboBox(palGroup);
    m_palModeCombo->addItem(trKey(QStringLiteral("import.pal_generate")), 0);
    if (m_currentSprite) {
        m_palModeCombo->addItem(trKey(QStringLiteral("import.pal_current")), 1);
    }
    m_palModeCombo->addItem(trKey(QStringLiteral("import.pal_custom")), 2);
    m_loadPalBtn = new QPushButton(trKey(QStringLiteral("palette.load")), palGroup);
    m_loadPalBtn->setEnabled(false);
    palRow->addWidget(m_palModeCombo, 1);
    palRow->addWidget(m_loadPalBtn);

    m_ditherCombo = new QComboBox(palGroup);
    m_ditherCombo->addItem(trKey(QStringLiteral("import.dither_none")), static_cast<int>(DitherMode::None));
    m_ditherCombo->addItem(trKey(QStringLiteral("import.dither_floyd")), static_cast<int>(DitherMode::FloydSteinberg));

    m_alphaThreshSpin = new QSpinBox(palGroup);
    m_alphaThreshSpin->setRange(0, 255);
    m_alphaThreshSpin->setValue(128);

    auto* chromaRow = new QHBoxLayout();
    m_chromaCheck = new QCheckBox(trKey(QStringLiteral("import.use_chroma")), palGroup);
    m_chromaBtn = new QPushButton(QStringLiteral("#0000FF"), palGroup);
    chromaRow->addWidget(m_chromaCheck);
    chromaRow->addWidget(m_chromaBtn);

    auto* origRow = new QHBoxLayout();
    m_originPresetCombo = new QComboBox(palGroup);
    m_originPresetCombo->addItem(trKey(QStringLiteral("import.origin_center")), 0);
    m_originPresetCombo->addItem(trKey(QStringLiteral("import.origin_topleft")), 1);
    m_originPresetCombo->addItem(trKey(QStringLiteral("import.origin_custom")), 2);
    m_originXSpin = new QSpinBox(palGroup);
    m_originXSpin->setRange(-4096, 4096);
    m_originYSpin = new QSpinBox(palGroup);
    m_originYSpin->setRange(-4096, 4096);
    m_originXSpin->setEnabled(false);
    m_originYSpin->setEnabled(false);
    origRow->addWidget(m_originPresetCombo);
    origRow->addWidget(m_originXSpin);
    origRow->addWidget(m_originYSpin);

    m_intervalSpin = new QDoubleSpinBox(palGroup);
    m_intervalSpin->setRange(0.01, 10.0);
    m_intervalSpin->setDecimals(3);
    m_intervalSpin->setValue(0.1);

    pForm->addRow(trKey(QStringLiteral("import.palette_mode")), palRow);
    pForm->addRow(trKey(QStringLiteral("import.dithering")), m_ditherCombo);
    pForm->addRow(trKey(QStringLiteral("import.alpha_threshold")), m_alphaThreshSpin);
    pForm->addRow(trKey(QStringLiteral("import.transparency_key")), chromaRow);
    pForm->addRow(trKey(QStringLiteral("import.frame_origin")), origRow);
    pForm->addRow(trKey(QStringLiteral("prop.interval")), m_intervalSpin);
    leftCol->addWidget(palGroup);

    mainSplit->addLayout(leftCol, 1);

    // Right column: live side-by-side preview
    auto* rightGroup = new QGroupBox(trKey(QStringLiteral("import.preview")), this);
    auto* rLayout = new QVBoxLayout(rightGroup);

    auto* origTitle = new QLabel(trKey(QStringLiteral("import.preview_original")), rightGroup);
    m_origPreview = new QLabel(rightGroup);
    m_origPreview->setMinimumSize(260, 180);
    m_origPreview->setAlignment(Qt::AlignCenter);
    m_origPreview->setFrameShape(QFrame::StyledPanel);

    auto* convTitle = new QLabel(trKey(QStringLiteral("import.preview_converted")), rightGroup);
    m_convPreview = new QLabel(rightGroup);
    m_convPreview->setMinimumSize(260, 180);
    m_convPreview->setAlignment(Qt::AlignCenter);
    m_convPreview->setFrameShape(QFrame::StyledPanel);

    m_summaryLabel = new QLabel(rightGroup);
    m_summaryLabel->setWordWrap(true);

    rLayout->addWidget(origTitle);
    rLayout->addWidget(m_origPreview, 1);
    rLayout->addWidget(convTitle);
    rLayout->addWidget(m_convPreview, 1);
    rLayout->addWidget(m_summaryLabel);
    mainSplit->addWidget(rightGroup, 1);

    root->addLayout(mainSplit, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
        if (m_convertedFrames.empty()) {
            QMessageBox::warning(this, windowTitle(), trKey(QStringLiteral("import.error_no_frames")));
            return;
        }
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);

    // Wire signals
    connect(m_browseBtn, &QPushButton::clicked, this, &ImportImageDialog::browseFiles);
    connect(m_loadPalBtn, &QPushButton::clicked, this, &ImportImageDialog::browseCustomPalette);
    connect(m_chromaBtn, &QPushButton::clicked, this, &ImportImageDialog::pickChromaColor);

    connect(m_palModeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        m_loadPalBtn->setEnabled(m_palModeCombo->currentData().toInt() == 2);
        updatePreviewAndConvert();
    });
    connect(m_originPresetCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        const bool custom = (m_originPresetCombo->currentData().toInt() == 2);
        m_originXSpin->setEnabled(custom);
        m_originYSpin->setEnabled(custom);
        updatePreviewAndConvert();
    });

    auto triggerUpdate = [this]() { updatePreviewAndConvert(); };
    connect(m_targetNewSpriteRadio, &QRadioButton::toggled, this, triggerUpdate);
    connect(m_texFormatCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, triggerUpdate);
    connect(m_ditherCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, triggerUpdate);
    connect(m_alphaThreshSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_chromaCheck, &QCheckBox::toggled, this, triggerUpdate);
    connect(m_originXSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_originYSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_intervalSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, triggerUpdate);
    connect(m_rowsSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_colsSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_cellWSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_cellHSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_offXSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_offYSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_spaceXSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_spaceYSpin, qOverload<int>(&QSpinBox::valueChanged), this, triggerUpdate);
    connect(m_skipEmptyCheck, &QCheckBox::toggled, this, triggerUpdate);
}

void ImportImageDialog::setInitialFiles(const QStringList& files) {
    m_filePaths = ImageIO::naturalSortPaths(files);
    updateSourceList();
    updatePreviewAndConvert();
}

void ImportImageDialog::browseFiles() {
    const QString filter = QStringLiteral("Images (*.png *.bmp *.tga)");
    if (m_mode == ImportMode::SpriteSheet) {
        const QString file = QFileDialog::getOpenFileName(
            this, trKey(QStringLiteral("dialog.import_sheet.title")), QString(), filter);
        if (!file.isEmpty()) {
            setInitialFiles({file});
        }
    } else {
        const QStringList files = QFileDialog::getOpenFileNames(
            this, trKey(QStringLiteral("dialog.import_images.title")), QString(), filter);
        if (!files.isEmpty()) {
            setInitialFiles(files);
        }
    }
}

void ImportImageDialog::browseCustomPalette() {
    const QString file = QFileDialog::getOpenFileName(
        this, trKey(QStringLiteral("palette.load")), QString(),
        QStringLiteral("Palette Files (*.pal *.gpl *.act *.lmp *.bin)"));
    if (file.isEmpty()) return;

    PaletteLoadResult res = PaletteUtils::loadPaletteFile(file);
    if (!res.ok) {
        QMessageBox::warning(this, trKey(QStringLiteral("palette.load")), res.errorMessage);
        return;
    }
    m_customPalette = res.palette;
    m_hasLoadedCustomPal = true;
    updatePreviewAndConvert();
}

void ImportImageDialog::pickChromaColor() {
    const QColor c = QColorDialog::getColor(m_chromaColor, this);
    if (c.isValid()) {
        m_chromaColor = c;
        m_chromaBtn->setText(c.name().toUpper());
        updatePreviewAndConvert();
    }
}

void ImportImageDialog::updateSourceList() {
    m_fileList->clear();
    m_loadedImages.clear();

    for (const QString& path : m_filePaths) {
        ImageLoadResult res = ImageIO::loadImage(path);
        if (res.ok) {
            m_loadedImages.append(res.image);
            m_fileList->addItem(QStringLiteral("%1 (%2x%3)")
                                    .arg(QFileInfo(path).fileName())
                                    .arg(res.image.width())
                                    .arg(res.image.height()));
        } else {
            QMessageBox::warning(this, windowTitle(), res.errorMessage);
        }
    }
}

std::vector<QImage> ImportImageDialog::extractSourceImages() const {
    std::vector<QImage> imgs;
    if (m_loadedImages.isEmpty()) return imgs;

    if (m_mode == ImportMode::SpriteSheet) {
        SpriteSheetSliceOptions opt;
        opt.rows = m_rowsSpin->value();
        opt.columns = m_colsSpin->value();
        opt.cellWidth = m_cellWSpin->value();
        opt.cellHeight = m_cellHSpin->value();
        opt.offsetX = m_offXSpin->value();
        opt.offsetY = m_offYSpin->value();
        opt.spacingX = m_spaceXSpin->value();
        opt.spacingY = m_spaceYSpin->value();
        opt.skipEmptyCells = m_skipEmptyCheck->isChecked();
        return ImageIO::sliceSpriteSheet(m_loadedImages.first(), opt);
    }

    imgs.reserve(static_cast<size_t>(m_loadedImages.size()));
    for (const QImage& img : m_loadedImages) {
        imgs.push_back(img);
    }
    return imgs;
}

QuantizeOptions ImportImageDialog::buildQuantizeOptions() const {
    QuantizeOptions opt;
    opt.targetFormat = static_cast<SpriteTexFormat>(m_texFormatCombo->currentData().toInt());
    opt.dither = static_cast<DitherMode>(m_ditherCombo->currentData().toInt());
    opt.alphaThreshold = m_alphaThreshSpin->value();
    opt.useChromaKey = m_chromaCheck->isChecked();
    opt.chromaKeyColor = m_chromaColor;

    const int palMode = m_palModeCombo->currentData().toInt();
    if (palMode == 1 && m_currentSprite) {
        opt.useCustomPalette = true;
        opt.customPalette = m_currentSprite->palette;
    } else if (palMode == 2) {
        opt.useCustomPalette = true;
        opt.customPalette = m_customPalette;
    } else {
        opt.useCustomPalette = false;
    }
    return opt;
}

void ImportImageDialog::updatePreviewAndConvert() {
    m_convertedFrames.clear();
    const std::vector<QImage> sources = extractSourceImages();
    if (sources.empty()) {
        m_origPreview->setText(trKey(QStringLiteral("import.no_image")));
        m_convPreview->setText(trKey(QStringLiteral("import.no_image")));
        m_summaryLabel->clear();
        return;
    }

    QuantizeOptions opt = buildQuantizeOptions();
    if (!opt.useCustomPalette && opt.targetFormat != SpriteTexFormat::IndexAlpha) {
        const int maxColors = (opt.targetFormat == SpriteTexFormat::AlphaTest) ? 255 : 256;
        std::array<RgbColor, 256> sharedPal = ColorQuantizer::generatePalette(sources, maxColors, opt.alphaThreshold);
        if (opt.targetFormat == SpriteTexFormat::AlphaTest) {
            sharedPal[255] = RgbColor{
                static_cast<uint8_t>(m_chromaColor.red()),
                static_cast<uint8_t>(m_chromaColor.green()),
                static_cast<uint8_t>(m_chromaColor.blue())
            };
        }
        opt.useCustomPalette = true;
        opt.customPalette = sharedPal;
    }

    const int preset = m_originPresetCombo->currentData().toInt();
    const float interval = static_cast<float>(m_intervalSpin->value());

    for (size_t i = 0; i < sources.size(); ++i) {
        const QImage& src = sources[i];
        int ox = m_originXSpin->value();
        int oy = m_originYSpin->value();
        if (preset == 0) {
            ox = -(src.width() / 2);
            oy = src.height() / 2;
        } else if (preset == 1) {
            ox = 0;
            oy = 0;
        }

        QuantizedFrameResult qres = ColorQuantizer::quantizeImage(src, opt, ox, oy, interval);
        if (i == 0) {
            m_convertedPalette = qres.palette;
        }
        m_convertedFrames.push_back(std::move(qres.frame));
    }

    // Preview first frame
    const QImage& firstSrc = sources.front();
    SpriteData tempSprite;
    tempSprite.texFormat = opt.targetFormat;
    tempSprite.palette = m_convertedPalette;
    tempSprite.paletteCount = 256;
    const QImage convImg = SpriteRenderer::renderFrameToRgba(m_convertedFrames.front(), tempSprite, true);

    auto scaleNearest = [](const QImage& img, const QSize& box) {
        if (img.isNull()) return QPixmap();
        const QSize target = img.size().scaled(box - QSize(12, 12), Qt::KeepAspectRatio);
        return QPixmap::fromImage(img.scaled(target, Qt::KeepAspectRatio, Qt::FastTransformation));
    };

    m_origPreview->setPixmap(scaleNearest(firstSrc, m_origPreview->size()));
    m_convPreview->setPixmap(scaleNearest(convImg, m_convPreview->size()));
    m_summaryLabel->setText(
        QStringLiteral("%1 frame(s) ready • First frame: %2x%3 px • Format: %4")
            .arg(m_convertedFrames.size())
            .arg(firstSrc.width())
            .arg(firstSrc.height())
            .arg(texFormatIdentifier(opt.targetFormat)));
}

bool ImportImageDialog::createNewSprite() const {
    return m_targetNewSpriteRadio->isChecked();
}

SpriteType ImportImageDialog::spriteType() const {
    return static_cast<SpriteType>(m_spriteTypeCombo->currentData().toInt());
}

SpriteTexFormat ImportImageDialog::targetTexFormat() const {
    return static_cast<SpriteTexFormat>(m_texFormatCombo->currentData().toInt());
}

bool ImportImageDialog::shouldReplacePalette() const {
    return m_palModeCombo->currentData().toInt() != 1;
}

} // namespace gss
