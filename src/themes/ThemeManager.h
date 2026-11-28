#pragma once

#include <QObject>
#include <QString>

namespace gss {

enum class ThemeMode {
    System = 0,
    Light = 1,
    Dark = 2
};

class ThemeManager : public QObject {
    Q_OBJECT
public:
    static ThemeManager& instance();

    void initialize();
    ThemeMode themeMode() const { return m_mode; }
    void setThemeMode(ThemeMode mode);

    bool isDarkActive() const { return m_darkActive; }
    QString accentColorHex() const { return m_accentHex; }

    void applyTheme();

signals:
    void themeChanged(bool isDark);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    explicit ThemeManager(QObject* parent = nullptr);

    bool detectSystemDarkMode() const;
    void applyDarkTheme();
    void applyLightTheme();

    ThemeMode m_mode = ThemeMode::System;
    bool m_darkActive = true;
    QString m_accentHex = QStringLiteral("#4C8ED9");
    bool m_applying = false;
};

} // namespace gss
