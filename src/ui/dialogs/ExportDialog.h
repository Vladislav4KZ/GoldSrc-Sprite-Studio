#pragma once

#include "../../core/sprite/SpriteData.h"
#include "../../io/image/ImageIO.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QLineEdit>
#include <QSpinBox>
#include <vector>

namespace gss {

class ExportDialog : public QDialog {
    Q_OBJECT
public:
    enum class Scope {
        CurrentFrame = 0,
        SelectedFrames = 1,
        AllFrames = 2,
        SpriteSheet = 3
    };

    ExportDialog(const SpriteData& sprite,
                 int currentFrame,
                 const QList<int>& selectedFrames,
                 bool defaultSpriteSheet,
                 QWidget* parent = nullptr);

    Scope exportScope() const;
    ImageFormat imageFormat() const;
    QString destinationPath() const;
    QString filePrefix() const;
    int sheetColumns() const;
    int sheetPadding() const;
    bool exportMetadataSidecar() const;
    std::vector<int> resolvedFrameIndices() const;

private slots:
    void browseDestination();
    void updateControlStates();

private:
    const SpriteData& m_sprite;
    int m_currentFrame = 0;
    QList<int> m_selectedFrames;

    QComboBox* m_scopeCombo = nullptr;
    QComboBox* m_formatCombo = nullptr;
    QLineEdit* m_destEdit = nullptr;
    QLineEdit* m_prefixEdit = nullptr;
    QSpinBox* m_colsSpin = nullptr;
    QSpinBox* m_padSpin = nullptr;
    QCheckBox* m_sidecarCheck = nullptr;
};

} // namespace gss
