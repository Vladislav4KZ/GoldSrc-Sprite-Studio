#pragma once

#include <QAction>
#include <QHash>
#include <QKeySequence>
#include <QObject>
#include <QString>
#include <vector>

namespace gss {

struct CommandEntry {
    QString id;
    QString categoryKey;
    QString labelKey;
    QKeySequence defaultShortcut;
    QKeySequence currentShortcut;
    QAction* action = nullptr;
};

class ShortcutManager : public QObject {
    Q_OBJECT
public:
    explicit ShortcutManager(QObject* parent = nullptr);

    void registerAction(const QString& id,
                        const QString& categoryKey,
                        const QString& labelKey,
                        const QKeySequence& defaultShortcut,
                        QAction* action);

    void loadFromSettings();
    void saveToSettings() const;

    bool setShortcut(const QString& id, const QKeySequence& seq);
    void resetAllToDefaults();

    QString findConflict(const QString& excludeId, const QKeySequence& seq) const;
    const std::vector<CommandEntry>& entries() const { return m_entries; }
    void retranslateActions();

signals:
    void shortcutsChanged();

private:
    std::vector<CommandEntry> m_entries;
    QHash<QString, size_t> m_indexById;
};

} // namespace gss
