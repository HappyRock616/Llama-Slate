// Llama Slate: reads (never writes) the llama.cpp presets and the Hermes / Hindsight settings.
#include "ConfigReader.h"

#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>
#include <QTextStream>

namespace
{
    struct KeyInfo { const char* key; const char* label; const char* note; };
    const KeyInfo KEYS[] = {
        { "alias",            "Also known as",          "Second name clients can use" },
        { "model",            "Model file",             "" },
        { "shard",            "Extra GGUF",             "Second file loaded with the model (Qwen4 engram / n-gram table)" },
        { "mmproj",           "Vision projector",       "Lets the model read images" },
        { "ctx-size",         "Context, all slots",     "Total tokens, split evenly over the slots" },
        { "parallel",         "Slots",                  "Requests served at the same time (0 = Tony, 1 = Hindsight)" },
        { "kv-unified",       "Shared KV cache",        "false = each slot keeps its own fixed share" },
        { "cache-ram",        "Prompt cache in RAM",    "MB of system RAM for saved prompts of idle slots" },
        { "cache-idle-slots", "Cache idle slots",       "Saves an idle slot's prompt to RAM and restores it" },
        { "spec-type",        "Speculative decoding",   "draft-mtp = the model's own draft heads; none = off" },
        { "spec-draft-n-max", "Draft depth",            "Tokens guessed ahead per step" },
        { "temp",             "Temperature",            "" },
        { "top-k",            "Top-k",                  "" },
        { "top-p",            "Top-p",                  "" },
        { "min-p",            "Min-p",                  "" },
        { "flash-attn",       "Flash attention",        "" },
        { "cache-type-k",     "KV cache type (K)",      "q8_0 halves KV memory versus f16" },
        { "cache-type-v",     "KV cache type (V)",      "" },
        { "jinja",            "Chat template",          "true = the model's own Jinja template" },
        { "load-mode",        "Load mode",              "none = read the file into memory (no mmap)" },
        { "fit",              "Fit to VRAM",            "Moves layers to RAM until the model fits the GPU" },
        { "n-gpu-layers",     "GPU layers",             "" },
        { "embedding",        "Embedding model",        "" },
        { "batch-size",       "Batch size",             "" },
        { "ubatch-size",      "Micro-batch size",       "" },
        { "threads",          "CPU threads",            "" },
    };

    QString StripComment(const QString& line)
    {
        bool sq = false, dq = false;
        for(int i = 0; i < line.size(); i++)
        {
            const QChar c = line[i];
            if(c == '\'' && !dq) sq = !sq;
            else if(c == '"' && !sq) dq = !dq;
            else if(c == '#' && !sq && !dq && (i == 0 || line[i - 1].isSpace()))
                return line.left(i);
        }
        return line;
    }

    QString Unquote(QString v)
    {
        v = v.trimmed();
        if(v.size() >= 2 && ((v.startsWith('"') && v.endsWith('"')) || (v.startsWith('\'') && v.endsWith('\''))))
            v = v.mid(1, v.size() - 2);
        return v;
    }

    bool ReadLines(const QString& path, QStringList* lines, QString* error)
    {
        QFile f(path);
        if(!f.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            if(error) *error = QString("can't open %1").arg(path);
            return false;
        }
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        while(!ts.atEnd())
            lines->append(ts.readLine());
        return true;
    }

    QVariantMap Section(const QVariantList& presets, const QString& name)
    {
        for(const QVariant& v : presets)
        {
            const QVariantMap s = v.toMap();
            if(s["name"].toString() == name)
                return s;
        }
        return {};
    }

    QString Key(const QVariantMap& section, const QString& key)
    {
        for(const QVariant& v : section["keys"].toList())
        {
            const QVariantMap k = v.toMap();
            if(k["key"].toString() == key)
                return k["value"].toString();
        }
        return {};
    }

    QVariantMap Row(const QString& group, const QString& label, const QString& value, const QString& state, const QString& note = {})
    {
        return { { "group", group }, { "label", label }, { "value", value }, { "state", state }, { "note", note } };
    }

    QString Tokens(qint64 n)
    {
        return QLocale(QLocale::English).toString(n);
    }
}

namespace ConfigReader
{
    QString Label(const QString& key)
    {
        for(const KeyInfo& k : KEYS)
            if(key == k.key) return k.label;
        return {};
    }

    QString Note(const QString& key)
    {
        for(const KeyInfo& k : KEYS)
            if(key == k.key) return k.note;
        return {};
    }

    QVariantList ReadPresets(const QString& iniPath, QString* error)
    {
        QStringList lines;
        if(!ReadLines(iniPath, &lines, error))
            return {};
        QVariantList out;
        QVariantMap cur;
        QVariantList keys;
        QStringList comments;
        auto flush = [&]() {
            if(!cur.isEmpty())
            {
                cur["keys"] = keys;
                out.append(cur);
            }
            cur.clear();
            keys.clear();
        };
        for(const QString& raw : lines)
        {
            const QString line = raw.trimmed();
            if(line.isEmpty())
                continue;
            if(line.startsWith(';') || line.startsWith('#'))
            {
                QString c = line.mid(1).trimmed();
                c.remove(QRegularExpression("^-+\\s*"));
                comments << c;
                continue;
            }
            if(line.startsWith('[') && line.endsWith(']'))
            {
                flush();
                const QString name = line.mid(1, line.size() - 2).trimmed();
                cur["name"]    = name;
                cur["global"]  = name == "*";
                cur["comment"] = comments.join(" ");
                comments.clear();
                continue;
            }
            comments.clear();
            const int eq = line.indexOf('=');
            if(eq <= 0 || cur.isEmpty())
                continue;
            const QString key   = line.left(eq).trimmed();
            const QString value = line.mid(eq + 1).trimmed();
            QVariantMap k { { "key", key }, { "value", value }, { "label", Label(key) }, { "note", Note(key) } };
            if(key == "model" || key == "shard" || key == "mmproj")
            {
                QFileInfo fi(value);
                k["exists"] = fi.exists();
                k["sizeGB"] = fi.exists() ? double(fi.size()) / 1e9 : 0.0;
                QString shown = fi.fileName();
                if(shown.startsWith("sha256-"))
                    shown = "Ollama blob " + shown.mid(7, 12) + "…";
                k["shown"] = shown;
            }
            keys.append(k);
        }
        flush();
        return out;
    }

    QHash<QString, QString> ReadYamlScalars(const QString& path, QString* error)
    {
        QHash<QString, QString> out;
        QStringList lines;
        if(!ReadLines(path, &lines, error))
            return out;
        QList<QPair<int, QString>> stack;   // indent -> key
        for(const QString& raw : lines)
        {
            QString line = StripComment(raw);
            if(line.trimmed().isEmpty())
                continue;
            const int indent = line.size() - QString(line).remove(QRegularExpression("^ +")).size();
            line = line.trimmed();
            if(line.startsWith("- "))
                continue;                          // lists are not needed here
            while(!stack.isEmpty() && stack.last().first >= indent)
                stack.removeLast();
            QString key, value;
            if(line.endsWith(':'))
                key = line.left(line.size() - 1);
            else
            {
                const int sep = line.indexOf(": ");
                if(sep <= 0)
                    continue;
                key   = line.left(sep);
                value = line.mid(sep + 2);
            }
            key = Unquote(key);
            QStringList path;
            for(const auto& s : stack)
                path << s.second;
            path << key;
            if(value.isEmpty())
                stack.append({ indent, key });
            else
                out[path.join('.')] = Unquote(value);
        }
        return out;
    }

    QHash<QString, QString> ReadEnv(const QString& path, QString* error)
    {
        QHash<QString, QString> out;
        QStringList lines;
        if(!ReadLines(path, &lines, error))
            return out;
        for(const QString& raw : lines)
        {
            const QString line = raw.trimmed();
            if(line.isEmpty() || line.startsWith('#'))
                continue;
            const int eq = line.indexOf('=');
            if(eq > 0)
                out[line.left(eq).trimmed()] = Unquote(line.mid(eq + 1));
        }
        return out;
    }

    QVariantList CrossCheck(const QVariantList& presets, const QString& loadedId,
                            const QString& hermesConfig, const QString& hindsightEnv)
    {
        QVariantList rows;
        QString herr, ierr;
        const auto hermes = ReadYamlScalars(hermesConfig, &herr);
        const auto hind   = ReadEnv(hindsightEnv, &ierr);

        const QString mainModel = hermes.value("model.default", hermes.value("model.model"));

        // The preset to compare against: the loaded one, else Hermes' main model
        auto findPreset = [&](const QString& name) -> QVariantMap {
            for(const QVariant& v : presets)
            {
                const QVariantMap s = v.toMap();
                if(s["global"].toBool()) continue;
                if(s["name"].toString() == name || Key(s, "alias") == name)
                    return s;
            }
            return {};
        };
        QVariantMap preset = findPreset(loadedId);
        if(preset.isEmpty())
            preset = findPreset(mainModel);
        const QString id    = preset["name"].toString();
        const QString alias = Key(preset, "alias");
        const qint64 ctx    = Key(preset, "ctx-size").toLongLong();
        const qint64 nSlots  = qMax<qint64>(1, Key(preset, "parallel").isEmpty() ? 1 : Key(preset, "parallel").toLongLong());
        const qint64 perSlot = ctx / nSlots;

        // llama.cpp
        const QString L = "llama.cpp";
        rows << Row(L, "Loaded model", loadedId.isEmpty() ? "none" : loadedId, loadedId.isEmpty() ? "info" : "ok");
        if(!preset.isEmpty())
        {
            rows << Row(L, "Preset compared", id, "info", alias.isEmpty() ? QString() : "also " + alias);
            rows << Row(L, "Context per slot", QString("%1 × %2").arg(Tokens(perSlot)).arg(nSlots), "info",
                        QString("ctx-size %1 / parallel %2").arg(ctx).arg(nSlots));
        }
        else
            rows << Row(L, "Preset compared", "not found", "warn", "Neither the loaded model nor Hermes' main model has a preset");

        // Hermes
        const QString H = "Hermes (Tony)";
        if(!herr.isEmpty())
            rows << Row(H, "config.yaml", "not readable", "warn", herr);
        else
        {
            const bool same = !mainModel.isEmpty() && (mainModel == id || mainModel == alias);
            rows << Row(H, "Main model", mainModel.isEmpty() ? "not set" : mainModel, same ? "ok" : "warn",
                        same ? "matches the preset" : "differs from the preset above");

            QString ctxValue;
            for(const QString& prov : { QString("llama-cpp-local"), QString("ollama") })
            {
                const QString base = "providers." + prov + ".models.";
                for(const QString& name : { mainModel, id, alias })
                    if(ctxValue.isEmpty() && !name.isEmpty())
                        ctxValue = hermes.value(base + name + ".context_length");
            }
            if(ctxValue.isEmpty())
                ctxValue = hermes.value("model.context_length");
            const bool ctxOk = !ctxValue.isEmpty() && ctxValue.toLongLong() == perSlot;
            rows << Row(H, "Context length", ctxValue.isEmpty() ? "not set" : Tokens(ctxValue.toLongLong()),
                        ctxOk ? "ok" : "warn", ctxOk ? "matches one slot" : QString("one slot is %1").arg(Tokens(perSlot)));

            QString effort;
            for(const QString& name : { mainModel, id, alias })
                if(effort.isEmpty() && !name.isEmpty())
                    effort = hermes.value("agent.reasoning_overrides." + name);
            const QString global = hermes.value("agent.reasoning_effort");
            rows << Row(H, "Reasoning", effort.isEmpty() ? global + " (default)" : effort,
                        (effort.isEmpty() ? global : effort) == "medium" ? "warn" : "ok",
                        (effort.isEmpty() ? global : effort) == "medium" ? "Qwen4 rejects medium" : "default " + global);

            const QString slot = hermes.value("providers.llama-cpp-local.extra_body.id_slot");
            rows << Row(H, "Slot", slot.isEmpty() ? "any" : slot, slot == "0" ? "ok" : "info");
            rows << Row(H, "Compression reasoning", hermes.value("auxiliary.compression.reasoning_effort", "default"), "info");
        }

        // Hindsight
        const QString M = "Hindsight (memory)";
        if(!ierr.isEmpty())
            rows << Row(M, "hermes.env", "not readable", "warn", ierr);
        else
        {
            const QString hm = hind.value("HINDSIGHT_API_LLM_MODEL");
            const bool same = !hm.isEmpty() && (hm == id || hm == alias || hm == mainModel);
            rows << Row(M, "Model", hm.isEmpty() ? "not set" : hm, same ? "ok" : "warn",
                        same ? "same model as Tony, so nothing reloads" : "different model: would swap the GPU model");
            const QString extra = hind.value("HINDSIGHT_API_LLM_EXTRA_BODY");
            QRegularExpressionMatch m = QRegularExpression("\"id_slot\"\\s*:\\s*(\\d+)").match(extra);
            const QString slot = m.hasMatch() ? m.captured(1) : QString();
            rows << Row(M, "Slot", slot.isEmpty() ? "any" : slot, slot == "1" ? "ok" : "warn",
                        slot == "1" ? "its own slot, Tony's stays cached" : "should be 1");
            rows << Row(M, "Provider", hind.value("HINDSIGHT_API_LLM_PROVIDER", "not set"), "info");
            rows << Row(M, "Timeout", hind.value("HINDSIGHT_API_LLM_TIMEOUT", "default") + " s", "info");
            for(const auto& [k, label] : { std::pair<QString, QString>{ "HINDSIGHT_API_RETAIN_LLM_REASONING_EFFORT", "Saving memories" },
                                           { "HINDSIGHT_API_CONSOLIDATION_LLM_REASONING_EFFORT", "Merging memories" },
                                           { "HINDSIGHT_API_MENTAL_MODEL_REFRESH_LLM_REASONING_EFFORT", "Summaries" } })
                rows << Row(M, label, hind.value(k, "default"), "info", "reasoning level");
        }
        return rows;
    }
}
