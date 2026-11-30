#include "DataTable.h"
#include <QSet>
#include <cmath>

bool DataTable::isMissing(const QString &s)
{
    const QString t = s.trimmed().toLower();
    return t.isEmpty() || t == "null" || t == "na" || t == "n/a" || t == "nan" || t == "none" || t == "-";
}

bool DataTable::parseNumber(const QString &s, double &out)
{
    QString t = s.trimmed();
    if (t.isEmpty()) return false;
    t.remove(QChar(0x20B9));
    t.remove('$');
    t.remove(',');
    t.remove('%');
    t.remove(' ');
    bool ok = false;
    out = t.toDouble(&ok);
    if (ok && (std::isnan(out) || std::isinf(out))) ok = false;
    return ok;
}

bool DataTable::parseDate(const QString &s, QDate &out)
{
    static const QStringList fmts = {"yyyy-MM-dd", "dd/MM/yyyy", "dd-MM-yyyy", "yyyy/MM/dd",
                                     "MM/dd/yyyy", "d/M/yyyy", "d-M-yyyy", "dd.MM.yyyy"};
    const QString t = s.trimmed();
    if (t.size() < 6) return false;
    for (const QString &f : fmts) {
        out = QDate::fromString(t, f);
        if (out.isValid()) return true;
    }
    return false;
}

bool DataTable::looksIdLike(const QString &h)
{
    const QString t = h.trimmed().toLower();
    return t == "id" || t.endsWith("_id") || t.endsWith(" id") || t.startsWith("id_") || t == "year"
           || t.contains("order no") || t.contains("index");
}

bool DataTable::looksMoney(const QString &h)
{
    const QString t = h.toLower();
    for (const char *k : {"sales", "revenue", "profit", "amount", "price", "cost", "income", "salary", "expense"})
        if (t.contains(k)) return true;
    return false;
}

int DataTable::monthIndex(const QString &s)
{
    static const QStringList full = {"january", "february", "march", "april", "may", "june", "july",
                                     "august", "september", "october", "november", "december"};
    const QString t = s.trimmed().toLower();
    if (t.size() < 3) return 0;
    for (int i = 0; i < 12; ++i)
        if (full[i] == t || full[i].left(3) == t || (i == 8 && t == "sept")) return i + 1;
    return 0;
}

ColType DataTable::columnType(int c) const
{
    int total = 0, nNum = 0, nDate = 0;
    for (const QStringList &r : rows) {
        if (c >= r.size() || isMissing(r[c])) continue;
        ++total;
        double d; QDate dt;
        if (parseNumber(r[c], d)) ++nNum;
        else if (parseDate(r[c], dt)) ++nDate;
        if (total >= 1000) break;
    }
    if (total == 0) return ColType::Text;
    if (nNum >= 0.9 * total) return ColType::Number;
    if (nDate >= 0.9 * total) return ColType::Date;
    return ColType::Text;
}

QVector<double> DataTable::numericColumn(int c) const
{
    QVector<double> v;
    v.reserve(rows.size());
    for (const QStringList &r : rows) {
        double d;
        if (c < r.size() && parseNumber(r[c], d)) v.push_back(d);
    }
    return v;
}

QStringList DataTable::textColumn(int c) const
{
    QStringList v;
    v.reserve(rows.size());
    for (const QStringList &r : rows) v << (c < r.size() ? r[c] : QString());
    return v;
}

int DataTable::uniqueCount(int c) const
{
    QSet<QString> s;
    for (const QStringList &r : rows)
        if (c < r.size() && !isMissing(r[c])) s.insert(r[c].trimmed());
    return s.size();
}

int DataTable::missingCount(int c) const
{
    int n = 0;
    for (const QStringList &r : rows)
        if (c >= r.size() || isMissing(r[c])) ++n;
    return n;
}
