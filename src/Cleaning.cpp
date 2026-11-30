#include "Cleaning.h"
#include "Stats.h"
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <numeric>

namespace Cleaning {

int removeDuplicates(DataTable &t)
{
    QSet<QString> seen;
    QVector<QStringList> out;
    for (const QStringList &r : t.rows) {
        const QString key = r.join(QChar(0x1F));
        if (seen.contains(key)) continue;
        seen.insert(key);
        out.push_back(r);
    }
    const int removed = t.rows.size() - out.size();
    t.rows = out;
    return removed;
}

int removeEmptyRows(DataTable &t)
{
    QVector<QStringList> out;
    for (const QStringList &r : t.rows) {
        bool empty = true;
        for (const QString &s : r) if (!DataTable::isMissing(s)) { empty = false; break; }
        if (!empty) out.push_back(r);
    }
    const int removed = t.rows.size() - out.size();
    t.rows = out;
    return removed;
}

bool dropColumn(DataTable &t, int col)
{
    if (col < 0 || col >= t.colCount()) return false;
    t.headers.removeAt(col);
    for (QStringList &r : t.rows) if (col < r.size()) r.removeAt(col);
    return true;
}

int removeEmptyColumns(DataTable &t)
{
    int removed = 0;
    for (int c = t.colCount() - 1; c >= 0; --c)
        if (t.missingCount(c) == t.rowCount()) { dropColumn(t, c); ++removed; }
    return removed;
}

int trimSpaces(DataTable &t)
{
    int n = 0;
    static const QRegularExpression multi("\\s{2,}");
    for (QStringList &r : t.rows)
        for (QString &s : r) {
            QString v = s.trimmed();
            v.replace(multi, " ");
            if (v != s) { s = v; ++n; }
        }
    for (QString &h : t.headers) h = h.trimmed();
    return n;
}

int replaceValues(DataTable &t, int col, const QString &from, const QString &to, bool contains)
{
    int n = 0;
    for (QStringList &r : t.rows)
        for (int c = 0; c < r.size(); ++c) {
            if (col >= 0 && c != col) continue;
            if (contains) {
                if (!from.isEmpty() && r[c].contains(from)) { r[c].replace(from, to); ++n; }
            } else if (r[c] == from) { r[c] = to; ++n; }
        }
    return n;
}

int removeNullRows(DataTable &t, int col)
{
    QVector<QStringList> out;
    for (const QStringList &r : t.rows) {
        bool bad = false;
        for (int c = 0; c < t.colCount(); ++c) {
            if (col >= 0 && c != col) continue;
            if (c >= r.size() || DataTable::isMissing(r[c])) { bad = true; break; }
        }
        if (!bad) out.push_back(r);
    }
    const int removed = t.rows.size() - out.size();
    t.rows = out;
    return removed;
}

int fillMissing(DataTable &t, int col, const QString &mode, const QString &custom)
{
    int filled = 0;
    for (int c = 0; c < t.colCount(); ++c) {
        if (col >= 0 && c != col) continue;
        QString fill = custom;
        const bool numeric = t.columnType(c) == ColType::Number;
        const QVector<double> nums = numeric ? t.numericColumn(c) : QVector<double>();
        if (mode == "Mean" && numeric) fill = QString::number(Stats::mean(nums), 'g', 12);
        else if (mode == "Median" && numeric) fill = QString::number(Stats::median(nums), 'g', 12);
        else if (mode == "Mode") {
            QStringList vals;
            for (const QStringList &r : t.rows) if (c < r.size() && !DataTable::isMissing(r[c])) vals << r[c];
            const auto f = Stats::frequency(vals);
            if (!f.isEmpty()) fill = f.first().first;
        } else if (mode == "Zero") fill = "0";
        else if ((mode == "Mean" || mode == "Median") && !numeric) continue;   // text column पर mean नहीं

        QString prev;
        for (QStringList &r : t.rows) {
            if (c >= r.size()) continue;
            if (DataTable::isMissing(r[c])) {
                if (mode == "Previous") { if (prev.isEmpty()) continue; r[c] = prev; }
                else r[c] = fill;
                ++filled;
            } else prev = r[c];
        }
    }
    return filled;
}

int removeSpecialChars(DataTable &t, int col)
{
    static const QRegularExpression bad("[^\\p{L}\\p{N}\\s.\\-_/:,]");
    int n = 0;
    for (QStringList &r : t.rows)
        for (int c = 0; c < r.size(); ++c) {
            if (col >= 0 && c != col) continue;
            QString v = r[c];
            v.remove(bad);
            if (v != r[c]) { r[c] = v; ++n; }
        }
    return n;
}

bool renameColumn(DataTable &t, int col, const QString &name)
{
    if (col < 0 || col >= t.colCount() || name.trimmed().isEmpty()) return false;
    t.headers[col] = name.trimmed();
    return true;
}

void sortBy(DataTable &t, int col, bool asc)
{
    if (col < 0 || col >= t.colCount()) return;
    const ColType type = t.columnType(col);
    const int n = t.rowCount();
    QVector<double> key(n, 0.0);
    QVector<bool> missing(n, false);
    for (int i = 0; i < n; ++i) {
        const QString &s = col < t.rows[i].size() ? t.rows[i][col] : QString();
        double d; QDate dt;
        if (DataTable::isMissing(s)) missing[i] = true;
        else if (type == ColType::Number) { if (DataTable::parseNumber(s, d)) key[i] = d; else missing[i] = true; }
        else if (type == ColType::Date) { if (DataTable::parseDate(s, dt)) key[i] = dt.toJulianDay(); else missing[i] = true; }
    }
    QVector<int> idx(n);
    std::iota(idx.begin(), idx.end(), 0);
    std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) {
        if (missing[a] != missing[b]) return !missing[a];          // missing हमेशा आख़िर में
        if (missing[a]) return false;
        if (type == ColType::Text) {
            const int c = QString::compare(t.rows[a][col], t.rows[b][col], Qt::CaseInsensitive);
            return asc ? c < 0 : c > 0;
        }
        return asc ? key[a] < key[b] : key[a] > key[b];
    });
    QVector<QStringList> out;
    out.reserve(n);
    for (int i : idx) out.push_back(t.rows[i]);
    t.rows = out;
}

int filterRows(DataTable &t, int col, const QString &op, const QString &value)
{
    if (col < 0 || col >= t.colCount()) return 0;
    double vnum = 0;
    const bool numericCompare = DataTable::parseNumber(value, vnum) && t.columnType(col) == ColType::Number;
    QVector<QStringList> out;
    for (const QStringList &r : t.rows) {
        const QString s = col < r.size() ? r[col] : QString();
        bool keep = false;
        if (op == "contains") keep = s.contains(value, Qt::CaseInsensitive);
        else if (numericCompare) {
            double d;
            if (DataTable::parseNumber(s, d)) {
                if (op == "=") keep = d == vnum; else if (op == "!=") keep = d != vnum;
                else if (op == ">") keep = d > vnum; else if (op == "<") keep = d < vnum;
                else if (op == ">=") keep = d >= vnum; else if (op == "<=") keep = d <= vnum;
            }
        } else {
            const int c = QString::compare(s.trimmed(), value.trimmed(), Qt::CaseInsensitive);
            if (op == "=") keep = c == 0; else if (op == "!=") keep = c != 0;
            else if (op == ">") keep = c > 0; else if (op == "<") keep = c < 0;
            else if (op == ">=") keep = c >= 0; else if (op == "<=") keep = c <= 0;
        }
        if (keep) out.push_back(r);
    }
    const int removed = t.rows.size() - out.size();
    t.rows = out;
    return removed;
}

bool splitColumn(DataTable &t, int col, const QString &delim)
{
    if (col < 0 || col >= t.colCount() || delim.isEmpty()) return false;
    int maxParts = 1;
    for (const QStringList &r : t.rows) maxParts = std::max(maxParts, int(r[col].split(delim).size()));
    if (maxParts < 2) return false;
    const QString base = t.headers[col];
    for (int k = 0; k < maxParts; ++k) t.headers.insert(col + 1 + k, QString("%1_%2").arg(base).arg(k + 1));
    for (QStringList &r : t.rows) {
        const QStringList parts = r[col].split(delim);
        for (int k = 0; k < maxParts; ++k) r.insert(col + 1 + k, k < parts.size() ? parts[k].trimmed() : QString());
    }
    return true;
}

bool mergeColumns(DataTable &t, int a, int b, const QString &sep, const QString &newName)
{
    if (a < 0 || b < 0 || a == b || a >= t.colCount() || b >= t.colCount()) return false;
    t.headers << (newName.isEmpty() ? t.headers[a] + "_" + t.headers[b] : newName);
    for (QStringList &r : t.rows) r << (r[a].trimmed() + sep + r[b].trimmed());
    return true;
}

int convertType(DataTable &t, int col, const QString &type)
{
    if (col < 0 || col >= t.colCount()) return 0;
    int n = 0;
    for (QStringList &r : t.rows) {
        if (col >= r.size()) continue;
        QString &s = r[col];
        if (type == "Number") {
            double d;
            if (DataTable::parseNumber(s, d)) { const QString v = QString::number(d, 'g', 15); if (v != s) { s = v; ++n; } }
            else if (!DataTable::isMissing(s)) { s.clear(); ++n; }          // invalid -> null
        } else if (type == "Date") {
            QDate d;
            if (DataTable::parseDate(s, d)) { const QString v = d.toString("yyyy-MM-dd"); if (v != s) { s = v; ++n; } }
            else if (!DataTable::isMissing(s)) { s.clear(); ++n; }
        }
    }
    return n;
}

} // namespace Cleaning
