#include "CsvIO.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace CsvIO {

QVector<QStringList> parse(const QString &text, QChar delim)
{
    QVector<QStringList> rows;
    QStringList row;
    QString field;
    bool inQ = false;
    const int n = text.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = text[i];
        if (inQ) {
            if (c == QChar('"')) {
                if (i + 1 < n && text[i + 1] == QChar('"')) { field += QChar('"'); ++i; }
                else inQ = false;
            } else field += c;
        } else {
            if (c == QChar('"')) inQ = true;
            else if (c == delim) { row << field; field.clear(); }
            else if (c == QChar('\n') || c == QChar('\r')) {
                if (c == QChar('\r') && i + 1 < n && text[i + 1] == QChar('\n')) ++i;
                row << field; field.clear();
                if (!(row.size() == 1 && row[0].isEmpty())) rows << row;
                row.clear();
            } else field += c;
        }
    }
    if (!field.isEmpty() || !row.isEmpty()) { row << field; rows << row; }
    return rows;
}

static void finalizeHeaders(QStringList &h)
{
    QSet<QString> seen;
    for (int i = 0; i < h.size(); ++i) {
        QString t = h[i].trimmed();
        if (t.isEmpty()) t = QString("Column %1").arg(i + 1);
        QString base = t; int k = 2;
        while (seen.contains(t)) t = base + "_" + QString::number(k++);
        seen.insert(t);
        h[i] = t;
    }
}

static void build(DataTable &out, const QVector<QStringList> &raw)
{
    out.headers = raw.first();
    finalizeHeaders(out.headers);
    out.rows.clear();
    out.rows.reserve(raw.size());
    const int nc = out.headers.size();
    for (int i = 1; i < raw.size(); ++i) {
        QStringList r = raw[i];
        while (r.size() < nc) r << QString();
        while (r.size() > nc) r.removeLast();
        out.rows.push_back(r);
    }
}

bool readDelimited(const QString &path, DataTable &out, QString *err)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { if (err) *err = f.errorString(); return false; }
    QString text = QString::fromUtf8(f.readAll());
    if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);
    const QString firstLine = text.section('\n', 0, 0);
    QChar delim = ',';
    int best = firstLine.count(',');
    for (QChar d : {QChar(';'), QChar('\t'), QChar('|')}) {
        const int c = firstLine.count(d);
        if (c > best) { best = c; delim = d; }
    }
    const QVector<QStringList> raw = parse(text, delim);
    if (raw.isEmpty()) { if (err) *err = "File खाली है"; return false; }
    build(out, raw);
    out.name = QFileInfo(path).completeBaseName();
    return true;
}

static QString jsonToString(const QJsonValue &v)
{
    switch (v.type()) {
    case QJsonValue::String: return v.toString();
    case QJsonValue::Double: {
        const double d = v.toDouble();
        return (d == static_cast<qint64>(d)) ? QString::number(static_cast<qint64>(d)) : QString::number(d, 'g', 15);
    }
    case QJsonValue::Bool: return v.toBool() ? "true" : "false";
    case QJsonValue::Null:
    case QJsonValue::Undefined: return QString();
    case QJsonValue::Array: return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact));
    case QJsonValue::Object: return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
    }
    return QString();
}

bool readJson(const QString &path, DataTable &out, QString *err)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { if (err) *err = f.errorString(); return false; }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (doc.isNull()) { if (err) *err = pe.errorString(); return false; }

    QJsonArray arr;
    if (doc.isArray()) arr = doc.array();
    else {
        const QJsonObject o = doc.object();
        bool found = false;
        for (auto it = o.begin(); it != o.end(); ++it)
            if (it.value().isArray()) { arr = it.value().toArray(); found = true; break; }
        if (!found) arr.append(o);
    }
    if (arr.isEmpty()) { if (err) *err = "JSON में records नहीं मिले"; return false; }

    out = DataTable();
    out.name = QFileInfo(path).completeBaseName();
    if (arr.first().isArray()) {                       // [[header...],[row...]]
        QVector<QStringList> raw;
        for (const QJsonValue &rv : arr) {
            QStringList r;
            for (const QJsonValue &c : rv.toArray()) r << jsonToString(c);
            raw << r;
        }
        build(out, raw);
        return true;
    }
    QStringList keys;
    QSet<QString> seen;
    for (const QJsonValue &rv : arr)
        for (const QString &k : rv.toObject().keys())
            if (!seen.contains(k)) { seen.insert(k); keys << k; }
    out.headers = keys;
    for (const QJsonValue &rv : arr) {
        const QJsonObject o = rv.toObject();
        QStringList r;
        for (const QString &k : keys) r << jsonToString(o.value(k));
        out.rows.push_back(r);
    }
    return true;
}

static QString csvEscape(const QString &s)
{
    if (s.contains(',') || s.contains('"') || s.contains('\n') || s.contains('\r')) {
        QString t = s;
        t.replace("\"", "\"\"");
        return "\"" + t + "\"";
    }
    return s;
}

bool writeCsv(const DataTable &t, const QString &path, QString *err, bool utf8Bom)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { if (err) *err = f.errorString(); return false; }
    if (utf8Bom) f.write("\xEF\xBB\xBF");               // Excel में ₹ / हिंदी सही दिखे
    QStringList h;
    for (const QString &s : t.headers) h << csvEscape(s);
    f.write(h.join(',').toUtf8() + "\r\n");
    for (const QStringList &r : t.rows) {
        QStringList o;
        for (const QString &s : r) o << csvEscape(s);
        f.write(o.join(',').toUtf8() + "\r\n");
    }
    return true;
}

} // namespace CsvIO
