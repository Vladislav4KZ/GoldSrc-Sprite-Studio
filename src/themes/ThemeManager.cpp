#include "ThemeManager.h"

#include <QApplication>
#include <QEvent>
#include <QPalette>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>

namespace gss {

ThemeManager& ThemeManager::instance() {
    static ThemeManager mgr;
    return mgr;
}

ThemeManager::ThemeManager(QObject* parent)
    : QObject(parent) {}

void ThemeManager::initialize() {
    if (qApp) {
        qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
        qApp->installEventFilter(this);
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
        connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, [this](Qt::ColorScheme) {
            if (m_mode == ThemeMode::System) {
                applyTheme();
            }
        });
#endif
    }
    applyTheme();
}

void ThemeManager::setThemeMode(ThemeMode mode) {
    if (m_mode != mode) {
        m_mode = mode;
        applyTheme();
    }
}

bool ThemeManager::detectSystemDarkMode() const {
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    if (qApp && qApp->styleHints()) {
        const Qt::ColorScheme cs = qApp->styleHints()->colorScheme();
        if (cs == Qt::ColorScheme::Dark) return true;
        if (cs == Qt::ColorScheme::Light) return false;
    }
#endif
#ifdef Q_OS_WIN
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
                  QSettings::NativeFormat);
    if (reg.contains(QStringLiteral("AppsUseLightTheme"))) {
        return reg.value(QStringLiteral("AppsUseLightTheme")).toInt() == 0;
    }
#endif
    if (qApp) {
        // Fallback: inspect default platform palette lightness before custom styling
        const QColor bg = QApplication::style()->standardPalette().color(QPalette::Window);
        return bg.lightness() < 128;
    }
    return true;
}

bool ThemeManager::eventFilter(QObject* watched, QEvent* event) {
    if (!m_applying && watched == qApp && m_mode == ThemeMode::System) {
        if (event->type() == QEvent::ApplicationPaletteChange ||
            event->type() == QEvent::ThemeChange) {
            applyTheme();
        }
    }
    return QObject::eventFilter(watched, event);
}

void ThemeManager::applyTheme() {
    if (!qApp) return;
    m_applying = true;

    bool dark = true;
    switch (m_mode) {
        case ThemeMode::Light:  dark = false; break;
        case ThemeMode::Dark:   dark = true; break;
        case ThemeMode::System: dark = detectSystemDarkMode(); break;
    }

    m_darkActive = dark;
    if (dark) {
        applyDarkTheme();
    } else {
        applyLightTheme();
    }

    m_applying = false;
    emit themeChanged(m_darkActive);
}

void ThemeManager::applyDarkTheme() {
    QPalette pal;
    const QColor windowBg(34, 37, 43);
    const QColor baseBg(26, 29, 34);
    const QColor altBg(42, 46, 54);
    const QColor buttonBg(47, 52, 61);
    const QColor textFg(226, 230, 236);
    const QColor dimFg(142, 150, 164);
    const QColor accent(76, 142, 217);

    pal.setColor(QPalette::Window, windowBg);
    pal.setColor(QPalette::WindowText, textFg);
    pal.setColor(QPalette::Base, baseBg);
    pal.setColor(QPalette::AlternateBase, altBg);
    pal.setColor(QPalette::ToolTipBase, QColor(44, 48, 56));
    pal.setColor(QPalette::ToolTipText, textFg);
    pal.setColor(QPalette::Text, textFg);
    pal.setColor(QPalette::Button, buttonBg);
    pal.setColor(QPalette::ButtonText, textFg);
    pal.setColor(QPalette::BrightText, Qt::white);
    pal.setColor(QPalette::Link, accent);
    pal.setColor(QPalette::Highlight, accent);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::Mid, QColor(58, 63, 75));
    pal.setColor(QPalette::Dark, QColor(24, 26, 30));
    pal.setColor(QPalette::Light, QColor(68, 74, 86));
    pal.setColor(QPalette::PlaceholderText, dimFg);
    pal.setColor(QPalette::Disabled, QPalette::Text, dimFg);
    pal.setColor(QPalette::Disabled, QPalette::WindowText, dimFg);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, dimFg);

    qApp->setPalette(pal);
    qApp->setStyleSheet(QStringLiteral(R"(
        QMainWindow::separator {
            background: #2C3038;
            width: 3px;
            height: 3px;
        }
        QDockWidget {
            font-weight: 600;
        }
        QDockWidget::title {
            background: #2B2F37;
            padding: 5px 8px;
            border-bottom: 1px solid #3A3F4B;
        }
        QMenuBar {
            background: #23262C;
            border-bottom: 1px solid #323640;
            padding: 2px 4px;
        }
        QMenuBar::item {
            padding: 4px 8px;
            border-radius: 3px;
        }
        QMenuBar::item:selected {
            background: #363C48;
        }
        QMenu {
            background: #262A31;
            border: 1px solid #3B414E;
            padding: 4px;
        }
        QMenu::item {
            padding: 5px 24px 5px 12px;
            border-radius: 3px;
        }
        QMenu::item:selected {
            background: #4C8ED9;
            color: #FFFFFF;
        }
        QToolBar {
            background: #272A31;
            border-bottom: 1px solid #353A45;
            spacing: 2px;
            padding: 3px 6px;
        }
        QToolButton {
            border: 1px solid transparent;
            border-radius: 3px;
            padding: 4px;
        }
        QToolButton:hover {
            background: #353B46;
            border-color: #464D5B;
        }
        QToolButton:checked {
            background: rgba(76, 142, 217, 0.25);
            border-color: #4C8ED9;
        }
        QTabWidget::pane {
            border: 1px solid #353A45;
        }
        QTabBar::tab {
            background: #262930;
            border: 1px solid #353A45;
            border-bottom: none;
            padding: 5px 12px;
            margin-right: 2px;
            border-top-left-radius: 3px;
            border-top-right-radius: 3px;
        }
        QTabBar::tab:selected {
            background: #313640;
            border-top: 2px solid #4C8ED9;
        }
        QStatusBar {
            background: #23262C;
            border-top: 1px solid #323640;
        }
        QListWidget, QTreeWidget, QTableWidget {
            background: #1C1F24;
            border: 1px solid #343944;
        }
        QLineEdit {
            background: #1E2127;
            border: 1px solid #3C424F;
            border-radius: 3px;
            padding: 3px 6px;
        }
        QLineEdit:focus {
            border-color: #4C8ED9;
        }
        QCheckBox::indicator {
            width: 15px;
            height: 15px;
            border-radius: 3px;
            border: 1px solid #6E788B;
            background: #1E2127;
        }
        QCheckBox::indicator:hover {
            border-color: #8E99AD;
        }
        QCheckBox::indicator:checked {
            background: #4C8ED9;
            border: 1px solid #6BA8EE;
            image: url(:/icons/check.svg);
        }
        QGroupBox {
            border: 1px solid #373D49;
            border-radius: 4px;
            margin-top: 6px;
            padding-top: 6px;
            font-weight: 600;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 8px;
            padding: 0 4px;
        }
        QPushButton {
            background: #323741;
            border: 1px solid #454C59;
            border-radius: 3px;
            padding: 5px 12px;
        }
        QPushButton:hover {
            background: #3C424E;
        }
        QPushButton:pressed {
            background: #2A2E37;
        }
        QDialogButtonBox {
            dialogbuttonbox-buttons-have-icons: 0;
        }
    )"));
}

void ThemeManager::applyLightTheme() {
    QPalette pal;
    const QColor windowBg(241, 243, 246);
    const QColor baseBg(252, 253, 254);
    const QColor altBg(234, 237, 242);
    const QColor buttonBg(232, 235, 240);
    const QColor textFg(28, 32, 38);
    const QColor dimFg(110, 118, 130);
    const QColor accent(37, 99, 235);

    pal.setColor(QPalette::Window, windowBg);
    pal.setColor(QPalette::WindowText, textFg);
    pal.setColor(QPalette::Base, baseBg);
    pal.setColor(QPalette::AlternateBase, altBg);
    pal.setColor(QPalette::ToolTipBase, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipText, textFg);
    pal.setColor(QPalette::Text, textFg);
    pal.setColor(QPalette::Button, buttonBg);
    pal.setColor(QPalette::ButtonText, textFg);
    pal.setColor(QPalette::BrightText, Qt::black);
    pal.setColor(QPalette::Link, accent);
    pal.setColor(QPalette::Highlight, accent);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::Mid, QColor(206, 212, 220));
    pal.setColor(QPalette::Dark, QColor(186, 193, 204));
    pal.setColor(QPalette::Light, QColor(255, 255, 255));
    pal.setColor(QPalette::PlaceholderText, dimFg);
    pal.setColor(QPalette::Disabled, QPalette::Text, dimFg);
    pal.setColor(QPalette::Disabled, QPalette::WindowText, dimFg);
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, dimFg);

    qApp->setPalette(pal);
    qApp->setStyleSheet(QStringLiteral(R"(
        QMainWindow::separator {
            background: #D4D9E1;
            width: 3px;
            height: 3px;
        }
        QDockWidget {
            font-weight: 600;
        }
        QDockWidget::title {
            background: #E5E8EE;
            padding: 5px 8px;
            border-bottom: 1px solid #CED4DF;
        }
        QMenuBar {
            background: #EAECEF;
            border-bottom: 1px solid #D2D7E0;
            padding: 2px 4px;
        }
        QMenuBar::item {
            padding: 4px 8px;
            border-radius: 3px;
        }
        QMenuBar::item:selected {
            background: #D7DCE4;
        }
        QMenu {
            background: #FFFFFF;
            border: 1px solid #C8CFD9;
            padding: 4px;
        }
        QMenu::item {
            padding: 5px 24px 5px 12px;
            border-radius: 3px;
        }
        QMenu::item:selected {
            background: #2563EB;
            color: #FFFFFF;
        }
        QToolBar {
            background: #ECEEF2;
            border-bottom: 1px solid #D2D7E0;
            spacing: 2px;
            padding: 3px 6px;
        }
        QToolButton {
            border: 1px solid transparent;
            border-radius: 3px;
            padding: 4px;
        }
        QToolButton:hover {
            background: #DCE0E8;
            border-color: #C4CBD6;
        }
        QToolButton:checked {
            background: rgba(37, 99, 235, 0.14);
            border-color: #2563EB;
        }
        QTabWidget::pane {
            border: 1px solid #CFD5DF;
        }
        QTabBar::tab {
            background: #E4E7ED;
            border: 1px solid #CFD5DF;
            border-bottom: none;
            padding: 5px 12px;
            margin-right: 2px;
            border-top-left-radius: 3px;
            border-top-right-radius: 3px;
        }
        QTabBar::tab:selected {
            background: #F6F7FA;
            border-top: 2px solid #2563EB;
        }
        QStatusBar {
            background: #EAECEF;
            border-top: 1px solid #D2D7E0;
        }
        QListWidget, QTreeWidget, QTableWidget {
            background: #FAFBFD;
            border: 1px solid #CFD5DF;
        }
        QLineEdit {
            background: #FFFFFF;
            border: 1px solid #C6CDD8;
            border-radius: 3px;
            padding: 3px 6px;
        }
        QLineEdit:focus {
            border-color: #2563EB;
        }
        QCheckBox::indicator {
            width: 15px;
            height: 15px;
            border-radius: 3px;
            border: 1px solid #8E97A6;
            background: #FFFFFF;
        }
        QCheckBox::indicator:hover {
            border-color: #2563EB;
        }
        QCheckBox::indicator:checked {
            background: #2563EB;
            border: 1px solid #1D4ED8;
            image: url(:/icons/check.svg);
        }
        QGroupBox {
            border: 1px solid #CFD5DF;
            border-radius: 4px;
            margin-top: 6px;
            padding-top: 6px;
            font-weight: 600;
        }
        QGroupBox::title {
            subcontrol-origin: margin;
            left: 8px;
            padding: 0 4px;
        }
        QPushButton {
            background: #E8EBF0;
            border: 1px solid #C6CDD8;
            border-radius: 3px;
            padding: 5px 12px;
        }
        QPushButton:hover {
            background: #DCE0E7;
        }
        QPushButton:pressed {
            background: #D0D5DE;
        }
        QDialogButtonBox {
            dialogbuttonbox-buttons-have-icons: 0;
        }
    )"));
}

} // namespace gss
