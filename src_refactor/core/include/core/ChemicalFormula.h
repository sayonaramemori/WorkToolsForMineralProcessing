#pragma once

#include <QString>
#include <QVector>
#include <utility>

namespace afs::chemical {

enum class Position { Normal, Subscript, Superscript };
struct Run {
    QString text;
    Position position;
};

inline bool hasMarkup(const QString& text) {
    return text.contains('_') || text.contains('^');
}

inline QVector<Run> parse(const QString& source) {
    QVector<Run> runs;
    const auto append = [&](QString text, Position position) {
        if (text.isEmpty()) return;
        if (!runs.isEmpty() && runs.back().position == position) runs.back().text += text;
        else runs.append({std::move(text), position});
    };
    for (qsizetype i = 0; i < source.size();) {
        const QChar marker = source[i++];
        if (marker != '_' && marker != '^') {
            append(marker, Position::Normal);
            continue;
        }
        QString value;
        if (i < source.size() && source[i] == '{') {
            const auto end = source.indexOf('}', i + 1);
            if (end < 0) {
                append(marker, Position::Normal);
                continue;
            }
            value = source.mid(i + 1, end - i - 1);
            i = end + 1;
        } else if (i < source.size() && source[i].isDigit()) {
            const auto start = i++;
            while (i < source.size() && (source[i].isDigit() || source[i] == '+' || source[i] == '-')) ++i;
            value = source.mid(start, i - start);
        } else if (i < source.size()) {
            value = source[i++];
        }
        append(value, marker == '_' ? Position::Subscript : Position::Superscript);
    }
    return runs;
}

inline QString html(const QString& source) {
    QString result;
    for (const auto& run : parse(source)) {
        const QString text = run.text.toHtmlEscaped().replace('\n', "<br>");
        if (run.position == Position::Normal) result += text;
        else if (run.position == Position::Subscript) result += "<sub>" + text + "</sub>";
        else result += "<sup>" + text + "</sup>";
    }
    return result;
}
}
