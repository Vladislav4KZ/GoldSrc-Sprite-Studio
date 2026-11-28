#include "AboutDialog.h"
#include "../../localization/TranslationManager.h"
#include "../../platform/PlatformIntegration.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>

namespace gss {

AboutDialog::AboutDialog(QWidget* parent)
    : QDialog(parent) {
    setWindowTitle(trKey(QStringLiteral("dialog.about.title")));
    setMinimumWidth(420);

    auto* root = new QVBoxLayout(this);
    root->setSpacing(10);

    auto* title = new QLabel(QStringLiteral("<h2>GoldSrc Sprite Studio 1.0.0</h2>"), this);
    auto* desc = new QLabel(trKey(QStringLiteral("dialog.about.description")), this);
    desc->setWordWrap(true);

    auto* tech = new QLabel(
        QStringLiteral("C++20 • Qt %1 • %2\nGoldSrc IDSP v2 (.spr) • PNG / BMP / TGA")
            .arg(QString::fromLatin1(qVersion()), PlatformIntegration::platformName()),
        this);
    tech->setWordWrap(true);

    root->addWidget(title);
    root->addWidget(desc);
    root->addWidget(tech);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(btns);
}

} // namespace gss
