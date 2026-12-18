// Llama Slate: reads (never writes) the llama.cpp presets and the Hermes / Hindsight settings that
// must agree with them, for the Settings screen.
#pragma once

#include <QHash>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

namespace ConfigReader
{
    // models.ini -> [{ name, comment, global(bool), keys: [{ key, value, label, note }] }], file order
    QVariantList ReadPresets(const QString& iniPath, QString* error = nullptr);

    // Very small YAML reader: "a.b.c" -> scalar value, for plain "key: value" maps (lists are skipped).
    QHash<QString, QString> ReadYamlScalars(const QString& path, QString* error = nullptr);

    // KEY=VALUE lines (comments and blanks skipped)
    QHash<QString, QString> ReadEnv(const QString& path, QString* error = nullptr);

    // Rows comparing llama.cpp, Hermes and Hindsight: [{ group, label, value, state("ok"|"warn"|"info"), note }]
    // presets = ReadPresets(); loadedId = the router's loaded model (may be empty)
    QVariantList CrossCheck(const QVariantList& presets, const QString& loadedId,
                            const QString& hermesConfig, const QString& hindsightEnv);

    // Friendly label + short explanation for a llama-server option, empty if unknown
    QString Label(const QString& key);
    QString Note(const QString& key);
}
