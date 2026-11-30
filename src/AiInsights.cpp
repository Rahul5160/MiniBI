#include "AiInsights.h"
#include "Analytics.h"
#include "Stats.h"
#include <QDate>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace AiInsights {

static bool hasAny(const QString &q, const QStringList &keys)
{
    for (const QString &k : keys) if (q.contains(k)) return true;
    return false;
}

int firstMeasure(const DataTable &t, int skip)
{
    for (int c = 0; c < t.colCount(); ++c)
        if (c != skip && !DataTable::looksIdLike(t.headers[c]) && t.columnType(c) == ColType::Number) return c;
    return -1;
}

int firstDimension(const DataTable &t, int skip)
{
    int dateCol = -1;
    for (int c = 0; c < t.colCount(); ++c) {
        if (c == skip || DataTable::looksIdLike(t.headers[c])) continue;
        const ColType ty = t.columnType(c);
        if (ty == ColType::Text) {
            const int u = t.uniqueCount(c);
            if (u >= 2 && u <= 50) return c;
        } else if (ty == ColType::Date && dateCol < 0) dateCol = c;
    }
    return dateCol;
}

static QString niceLabel(const QString &l)
{
    const QDate d = QDate::fromString(l + "-01", "yyyy-MM-dd");
    return (l.size() == 7 && d.isValid()) ? d.toString("MMMM yyyy") : l;
}

QString recommendChart(const DataTable &t, int x, int y)
{
    const bool xv = x >= 0 && x < t.colCount(), yv = y >= 0 && y < t.colCount();
    if (xv && yv) {
        const ColType tx = t.columnType(x), ty = t.columnType(y);
        if (tx == ColType::Number && ty == ColType::Number) return "Scatter";
        if (tx == ColType::Date) return "Line";
        if (ty == ColType::Number) {
            const int u = t.uniqueCount(x);
            if (u <= 5) return "Pie";
            return "Bar";
        }
    }
    if (yv && t.columnType(y) == ColType::Number) return "Histogram";
    return "Bar";
}

QVector<QPair<QString, QString>> kpis(const DataTable &t)
{
    QVector<QPair<QString, QString>> k;
    k.push_back({"Total Records", Stats::fmtNum(t.rowCount())});
    int added = 0;
    for (int c = 0; c < t.colCount() && added < 3; ++c) {
        if (DataTable::looksIdLike(t.headers[c]) || t.columnType(c) != ColType::Number) continue;
        const QVector<double> v = t.numericColumn(c);
        if (v.isEmpty()) continue;
        const bool money = DataTable::looksMoney(t.headers[c]);
        k.push_back({"Total " + t.headers[c], Stats::fmtNum(Stats::sum(v), money)});
        if (added == 0) k.push_back({"Average " + t.headers[c], Stats::fmtNum(Stats::mean(v), money)});
        ++added;
    }
    while (k.size() > 5) k.removeLast();
    return k;
}

QString autoAnalyze(const DataTable &t)
{
    if (t.isEmpty()) return "<p>पहले data import करें।</p>";
    QString h;
    int nNum = 0, nDate = 0, nText = 0, missing = 0;
    for (int c = 0; c < t.colCount(); ++c) {
        switch (t.columnType(c)) { case ColType::Number: ++nNum; break; case ColType::Date: ++nDate; break; default: ++nText; }
        missing += t.missingCount(c);
    }
    QSet<QString> seen; int dup = 0;
    for (const QStringList &r : t.rows) { const QString k = r.join(QChar(0x1F)); if (seen.contains(k)) ++dup; else seen.insert(k); }

    h += QString("<h2>Dataset Overview</h2><ul><li><b>%1</b> rows, <b>%2</b> columns (%3 numeric, %4 text, %5 date)</li>"
                 "<li>Missing cells: <b>%6</b> | Duplicate rows: <b>%7</b></li></ul>")
             .arg(t.rowCount()).arg(t.colCount()).arg(nNum).arg(nText).arg(nDate).arg(missing).arg(dup);

    QString quality;
    for (int c = 0; c < t.colCount(); ++c) {
        const int m = t.missingCount(c);
        if (m > 0) quality += QString("<li>%1: %2 missing (%3%)</li>").arg(t.headers[c].toHtmlEscaped()).arg(m)
                                 .arg(QString::number(100.0 * m / std::max(1, t.rowCount()), 'f', 1));
    }
    if (dup > 0) quality += QString("<li>%1 duplicate rows - Transform → Remove Duplicates</li>").arg(dup);
    if (!quality.isEmpty()) h += "<h2>Data Quality Alerts</h2><ul>" + quality + "</ul>";
    else h += "<p>Data quality: कोई missing value या duplicate नहीं मिला.</p>";

    QVector<int> measures;
    for (int c = 0; c < t.colCount(); ++c)
        if (t.columnType(c) == ColType::Number && !DataTable::looksIdLike(t.headers[c])) measures << c;

    if (!measures.isEmpty()) {
        h += "<h2>Numeric Insights</h2><ul>";
        for (int i = 0; i < measures.size() && i < 8; ++i) {
            const int c = measures[i];
            const QVector<double> v = t.numericColumn(c);
            const Stats::Summary s = Stats::summarize(v);
            const bool money = DataTable::looksMoney(t.headers[c]);
            QString line = QString("<li><b>%1</b>: mean %2, median %3, min %4, max %5, std %6")
                               .arg(t.headers[c].toHtmlEscaped(), Stats::fmtNum(s.mean, money), Stats::fmtNum(s.median, money),
                                    Stats::fmtNum(s.min, money), Stats::fmtNum(s.max, money), Stats::fmtNum(s.stddev, false));
            const int out = Analytics::outliersIQR(v).size();
            if (out > 0) line += QString("; <font color='#d9480f'>%1 outliers (IQR rule)</font>").arg(out);
            if (s.median != 0 && s.mean > s.median * 1.15) line += "; right-skewed (कुछ बहुत बड़े values)";
            h += line + "</li>";
        }
        h += "</ul>";
    }

    QString corr;
    for (int i = 0; i < measures.size(); ++i)
        for (int j = i + 1; j < measures.size(); ++j) {
            const double r = Stats::correlation(t.numericColumn(measures[i]), t.numericColumn(measures[j]));
            if (std::fabs(r) >= 0.6)
                corr += QString("<li>%1 ↔ %2: r = %3 (%4 %5)</li>").arg(t.headers[measures[i]].toHtmlEscaped(), t.headers[measures[j]].toHtmlEscaped())
                            .arg(r, 0, 'f', 2).arg(std::fabs(r) >= 0.8 ? "strong" : "moderate", r > 0 ? "positive" : "negative");
        }
    h += corr.isEmpty() ? "" : "<h2>Correlation Insights</h2><ul>" + corr + "</ul>";

    // Trend (date या month column + पहला measure)
    int dateCol = -1;
    for (int c = 0; c < t.colCount(); ++c) {
        if (t.columnType(c) == ColType::Date) { dateCol = c; break; }
        if (t.columnType(c) == ColType::Text) {
            const Analytics::Grouped g = Analytics::aggregate(t, c, -1, "Count", false, 0);
            if (g.chronological) { dateCol = c; break; }
        }
    }
    if (dateCol >= 0 && !measures.isEmpty()) {
        const int m = measures.first();
        const Analytics::Grouped g = Analytics::aggregate(t, dateCol, m, "Sum", false, 0);
        if (g.values.size() >= 3) {
            const bool money = DataTable::looksMoney(t.headers[m]);
            const auto mx = std::max_element(g.values.begin(), g.values.end());
            const auto mn = std::min_element(g.values.begin(), g.values.end());
            const int ix = int(mx - g.values.begin()), in = int(mn - g.values.begin());
            QVector<double> idx(g.values.size());
            for (int i = 0; i < idx.size(); ++i) idx[i] = i;
            const Analytics::Regression r = Analytics::linearRegression(idx, g.values);
            const QVector<double> fc = Analytics::forecast(g.values, 3);
            h += QString("<h2>Trend & Forecast (%1 by %2)</h2><ul>"
                         "<li>Best period: <b>%3</b> (%4) | Weakest: <b>%5</b> (%6)</li>"
                         "<li>Trend: <b>%7</b> (R² = %8)</li>"
                         "<li>Next 3 periods forecast: %9</li></ul>")
                     .arg(t.headers[m].toHtmlEscaped(), t.headers[dateCol].toHtmlEscaped(), niceLabel(g.labels[ix]), Stats::fmtNum(*mx, money),
                          niceLabel(g.labels[in]), Stats::fmtNum(*mn, money),
                          r.slope > 0 ? "upward ↑" : (r.slope < 0 ? "downward ↓" : "flat"))
                     .arg(r.r2, 0, 'f', 2)
                     .arg(QString::number(fc[0], 'f', 0) + ", " + QString::number(fc[1], 'f', 0) + ", " + QString::number(fc[2], 'f', 0));
        }
    }

    // Category insights
    const int dim = firstDimension(t);
    if (dim >= 0 && !measures.isEmpty() && t.columnType(dim) == ColType::Text) {
        const int m = measures.first();
        const Analytics::Grouped g = Analytics::aggregate(t, dim, m, "Sum", true, 0);
        if (!g.labels.isEmpty()) {
            const double total = Stats::sum(g.values);
            const bool money = DataTable::looksMoney(t.headers[m]);
            h += QString("<h2>Top %1 by %2</h2><ul><li>Leader: <b>%3</b> - %4 (%5%)</li>")
                     .arg(t.headers[dim].toHtmlEscaped(), t.headers[m].toHtmlEscaped(), g.labels[0].toHtmlEscaped(),
                          Stats::fmtNum(g.values[0], money), total ? QString::number(g.values[0] / total * 100, 'f', 1) : "0");
            if (g.labels.size() > 1) h += QString("<li>Lowest: <b>%1</b> - %2</li>").arg(g.labels.last().toHtmlEscaped(), Stats::fmtNum(g.values.last(), money));
            h += "</ul>";
        }
    }

    h += "<h2>Smart KPI Suggestions</h2><ul>";
    for (const auto &k : kpis(t)) h += QString("<li>%1: <b>%2</b></li>").arg(k.first.toHtmlEscaped(), k.second);
    h += "</ul><h2>Recommended Charts</h2><ul>";
    if (dim >= 0 && !measures.isEmpty())
        h += QString("<li>%1 vs %2 → <b>%3 Chart</b></li>").arg(t.headers[dim].toHtmlEscaped(), t.headers[measures[0]].toHtmlEscaped(), recommendChart(t, dim, measures[0]));
    if (!measures.isEmpty()) h += QString("<li>Distribution of %1 → <b>Histogram / Box Plot</b></li>").arg(t.headers[measures[0]].toHtmlEscaped());
    if (measures.size() >= 2) h += QString("<li>%1 vs %2 → <b>Scatter Plot</b></li>").arg(t.headers[measures[0]].toHtmlEscaped(), t.headers[measures[1]].toHtmlEscaped());
    h += "</ul>";
    return h;
}

Answer answer(const DataTable &t, const QString &query)
{
    Answer a;
    const QString q = query.toLower();
    if (t.isEmpty()) { a.html = "<p>पहले data import करें।</p>"; return a; }

    // --- value column
    int vc = -1;
    for (int c = 0; c < t.colCount() && vc < 0; ++c)
        if (t.columnType(c) == ColType::Number && q.contains(t.headers[c].toLower())) vc = c;
    if (vc < 0) {
        const QStringList syn = {"sales", "revenue", "profit", "amount", "price", "cost", "quantity", "qty", "expense", "income"};
        for (const QString &k : syn) {
            if (!q.contains(k)) continue;
            for (int c = 0; c < t.colCount(); ++c)
                if (t.columnType(c) == ColType::Number && t.headers[c].toLower().contains(k)) { vc = c; break; }
            if (vc >= 0) break;
        }
    }
    if (vc < 0 && q.contains(QStringLiteral("बिक्री")))
        for (int c = 0; c < t.colCount(); ++c) if (t.columnType(c) == ColType::Number && t.headers[c].toLower().contains("sales")) { vc = c; break; }
    if (vc < 0) vc = firstMeasure(t);

    // --- group column
    int gc = -1;
    for (int c = 0; c < t.colCount() && gc < 0; ++c)
        if (c != vc && t.columnType(c) != ColType::Number && q.contains(t.headers[c].toLower())) gc = c;
    if (gc < 0 && hasAny(q, {"month", QStringLiteral("महीन")})) {
        for (int c = 0; c < t.colCount() && gc < 0; ++c) if (t.headers[c].toLower().contains("month")) gc = c;
        for (int c = 0; c < t.colCount() && gc < 0; ++c) if (t.columnType(c) == ColType::Date) gc = c;
    }
    if (gc < 0 && hasAny(q, {"which", "top", "best", "worst", " by ", " per ", "each", QStringLiteral("कौन"), QStringLiteral("किस")}))
        gc = firstDimension(t, vc);

    const bool wantMin = hasAny(q, {"min", "lowest", "least", "worst", QStringLiteral("सबसे कम")});
    const bool wantAvg = hasAny(q, {"average", "mean", "avg", QStringLiteral("औसत")});
    const bool wantCount = hasAny(q, {"count", "how many", "number of", QStringLiteral("कितने")});
    const bool wantPredict = hasAny(q, {"predict", "forecast", "next", "future", QStringLiteral("भविष्य")});
    const QString agg = wantCount ? "Count" : (wantAvg ? "Average" : "Sum");

    if (vc < 0 && !wantCount) { a.html = "<p>Dataset में कोई numeric column नहीं मिला।</p>"; return a; }
    const QString vname = vc >= 0 ? t.headers[vc] : QString("records");
    const bool money = vc >= 0 && DataTable::looksMoney(vname);

    if (wantPredict) {
        if (gc < 0)
            for (int c = 0; c < t.colCount() && gc < 0; ++c)
                if (t.columnType(c) == ColType::Date) gc = c;
        QVector<double> series; QStringList labels;
        if (gc >= 0) { const auto g = Analytics::aggregate(t, gc, vc, "Sum", false, 0); series = g.values; labels = g.labels; }
        else series = t.numericColumn(vc);
        if (series.size() < 3) { a.html = "<p>Prediction के लिए कम से कम 3 data points चाहिए।</p>"; return a; }
        const QVector<double> fc = Analytics::forecast(series, 3);
        a.html = QString("<h3>Forecast: %1</h3><ul>").arg(vname.toHtmlEscaped());
        for (int i = 0; i < fc.size(); ++i) a.html += QString("<li>Next period +%1: <b>%2</b></li>").arg(i + 1).arg(Stats::fmtNum(std::max(0.0, fc[i]), money));
        a.html += "<li>Method: linear trend regression</li></ul><p>Recommended Chart: <b>Line Chart</b></p>";
        for (int i = 0; i < series.size(); ++i) { a.labels << (i < labels.size() ? niceLabel(labels[i]) : QString::number(i + 1)); a.values.push_back(series[i]); }
        for (int i = 0; i < fc.size(); ++i) { a.labels << QString("F+%1").arg(i + 1); a.values.push_back(fc[i]); }
        a.chart = "Line";
        return a;
    }

    if (gc >= 0) {
        const Analytics::Grouped g = Analytics::aggregate(t, gc, vc, agg, false, 0);
        if (g.labels.isEmpty()) { a.html = "<p>इस सवाल के लिए data नहीं मिला।</p>"; return a; }
        const bool hasOp = hasAny(q, {"max", "highest", "most", "best", "top", "maximum", "min", "lowest", "least", "worst",
                                      QStringLiteral("सबसे"), "which", QStringLiteral("कौन"), QStringLiteral("किस")});
        for (const QString &l : g.labels) a.labels << niceLabel(l);
        a.values = g.values;
        const double total = Stats::sum(g.values);
        if (hasOp || !g.chronological) {
            const auto it = wantMin ? std::min_element(g.values.begin(), g.values.end()) : std::max_element(g.values.begin(), g.values.end());
            const int i = int(it - g.values.begin());
            a.html = QString("<h3>%1 %2 %3</h3><ul><li>%4: <b>%5</b></li><li>%6 of %7: <b>%8</b></li><li>Share of total: <b>%9%</b></li>")
                         .arg(wantMin ? "Minimum" : "Maximum", agg == "Sum" ? QString() : agg, vname.toHtmlEscaped(), t.headers[gc].toHtmlEscaped(), niceLabel(g.labels[i]).toHtmlEscaped(),
                              agg, vname.toHtmlEscaped(), Stats::fmtNum(g.values[i], money && agg != "Count"))
                         .arg(total ? QString::number(g.values[i] / total * 100.0, 'f', 1) : "0");
            if (g.chronological && i > 0 && g.values[i - 1] != 0)
                a.html += QString("<li>Growth vs previous period: <b>%1%</b></li>").arg((g.values[i] - g.values[i - 1]) / std::fabs(g.values[i - 1]) * 100.0, 0, 'f', 1);
            a.html += QString("<li>Total: %1</li></ul>").arg(Stats::fmtNum(total, money && agg != "Count"));
        } else {
            a.html = QString("<h3>%1 of %2 by %3</h3><ul><li>Total: <b>%4</b></li><li>Periods: %5</li></ul>")
                         .arg(agg, vname.toHtmlEscaped(), t.headers[gc].toHtmlEscaped(), Stats::fmtNum(total, money && agg != "Count")).arg(g.labels.size());
        }
        a.chart = g.chronological ? "Line" : (g.labels.size() <= 5 && hasAny(q, {"share", "percent", "proportion"}) ? "Pie" : "Bar");
        if (!g.chronological && g.labels.size() > 15) {       // बहुत categories -> top 15 sorted
            const Analytics::Grouped s = Analytics::aggregate(t, gc, vc, agg, true, 15);
            a.labels = s.labels; a.values = s.values;
        }
        a.html += QString("<p>Recommended Chart: <b>%1 Chart</b></p>").arg(a.chart);
        return a;
    }

    // overall
    const QVector<double> v = vc >= 0 ? t.numericColumn(vc) : QVector<double>();
    const Stats::Summary s = Stats::summarize(v);
    if (wantCount) a.html = QString("<h3>Count</h3><p>Total records: <b>%1</b></p>").arg(t.rowCount());
    else if (wantAvg) a.html = QString("<h3>Average %1</h3><p><b>%2</b> (median %3)</p>").arg(vname.toHtmlEscaped(), Stats::fmtNum(s.mean, money), Stats::fmtNum(s.median, money));
    else if (wantMin) a.html = QString("<h3>Minimum %1</h3><p><b>%2</b></p>").arg(vname.toHtmlEscaped(), Stats::fmtNum(s.min, money));
    else if (hasAny(q, {"max", "highest", "largest", QStringLiteral("सबसे")})) a.html = QString("<h3>Maximum %1</h3><p><b>%2</b></p>").arg(vname.toHtmlEscaped(), Stats::fmtNum(s.max, money));
    else a.html = QString("<h3>%1</h3><ul><li>Total: <b>%2</b></li><li>Average: %3</li><li>Min / Max: %4 / %5</li><li>Records: %6</li></ul>")
                      .arg(vname.toHtmlEscaped(), Stats::fmtNum(s.sum, money), Stats::fmtNum(s.mean, money), Stats::fmtNum(s.min, money), Stats::fmtNum(s.max, money)).arg(s.count);
    a.html += "<p>Recommended Chart: <b>Histogram</b></p>";
    a.chart = "Histogram";
    a.values = v;
    return a;
}

} // namespace AiInsights
