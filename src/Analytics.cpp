#include "Analytics.h"
#include "Stats.h"
#include <QHash>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace Analytics {

Regression linearRegression(const QVector<double> &x, const QVector<double> &y)
{
    Regression r;
    const int n = std::min(x.size(), y.size());
    if (n < 2) return r;
    const double mx = Stats::mean(x.mid(0, n)), my = Stats::mean(y.mid(0, n));
    double sxx = 0, sxy = 0, syy = 0;
    for (int i = 0; i < n; ++i) {
        sxx += (x[i] - mx) * (x[i] - mx);
        sxy += (x[i] - mx) * (y[i] - my);
        syy += (y[i] - my) * (y[i] - my);
    }
    if (sxx == 0) return r;
    r.slope = sxy / sxx;
    r.intercept = my - r.slope * mx;
    r.r2 = syy == 0 ? 1.0 : (sxy * sxy) / (sxx * syy);
    return r;
}

QVector<double> forecast(const QVector<double> &y, int periods)
{
    QVector<double> idx(y.size());
    std::iota(idx.begin(), idx.end(), 0.0);
    const Regression r = linearRegression(idx, y);
    QVector<double> out;
    for (int i = 0; i < periods; ++i) out.push_back(r.intercept + r.slope * (y.size() + i));
    return out;
}

QVector<double> movingAverage(const QVector<double> &y, int w)
{
    QVector<double> out;
    for (int i = 0; i < y.size(); ++i) {
        const int lo = std::max(0, i - w + 1);
        out.push_back(Stats::mean(y.mid(lo, i - lo + 1)));
    }
    return out;
}

QVector<int> outliersIQR(const QVector<double> &v, double k)
{
    QVector<int> out;
    if (v.size() < 4) return out;
    const double q1 = Stats::percentile(v, 25), q3 = Stats::percentile(v, 75), iqr = q3 - q1;
    const double lo = q1 - k * iqr, hi = q3 + k * iqr;
    for (int i = 0; i < v.size(); ++i) if (v[i] < lo || v[i] > hi) out.push_back(i);
    return out;
}

QVector<double> growthPct(const QVector<double> &v)
{
    QVector<double> g;
    for (int i = 1; i < v.size(); ++i) g.push_back(v[i - 1] == 0 ? 0.0 : (v[i] - v[i - 1]) / std::fabs(v[i - 1]) * 100.0);
    return g;
}

QVector<AbcItem> abcAnalysis(const QStringList &labels, const QVector<double> &values)
{
    QVector<AbcItem> items;
    double total = 0;
    for (int i = 0; i < labels.size() && i < values.size(); ++i) { items.push_back({labels[i], values[i], 0, 'C'}); total += values[i]; }
    std::stable_sort(items.begin(), items.end(), [](const AbcItem &a, const AbcItem &b) { return a.value > b.value; });
    double run = 0;
    for (AbcItem &it : items) {
        run += it.value;
        it.cumPct = total == 0 ? 0 : run / total * 100.0;
        it.cls = it.cumPct <= 80.0 ? 'A' : (it.cumPct <= 95.0 ? 'B' : 'C');
    }
    // पहला item हमेशा A (अगर वह अकेला ही 80% पार कर दे)
    if (!items.isEmpty()) items[0].cls = 'A';
    return items;
}

KMeansResult kmeans(const QVector<double> &x, const QVector<double> &y, int k, int iterations)
{
    KMeansResult res;
    const int n = std::min(x.size(), y.size());
    if (n == 0 || k < 1) return res;
    k = std::min(k, n);
    const double mx = Stats::mean(x.mid(0, n)), my = Stats::mean(y.mid(0, n));
    double sx = Stats::stddev(x.mid(0, n)), sy = Stats::stddev(y.mid(0, n));
    if (sx == 0) sx = 1;
    if (sy == 0) sy = 1;
    QVector<QPointF> pts(n);
    for (int i = 0; i < n; ++i) pts[i] = QPointF((x[i] - mx) / sx, (y[i] - my) / sy);

    QVector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return pts[a].x() < pts[b].x(); });
    QVector<QPointF> c(k);
    for (int j = 0; j < k; ++j) c[j] = pts[order[(j * (n - 1)) / std::max(1, k - 1 ? k - 1 : 1)]];   // deterministic init

    res.assign = QVector<int>(n, 0);
    for (int it = 0; it < iterations; ++it) {
        bool changed = false;
        for (int i = 0; i < n; ++i) {
            int best = 0; double bd = 1e300;
            for (int j = 0; j < k; ++j) {
                const double dx = pts[i].x() - c[j].x(), dy = pts[i].y() - c[j].y();
                const double d = dx * dx + dy * dy;
                if (d < bd) { bd = d; best = j; }
            }
            if (res.assign[i] != best) { res.assign[i] = best; changed = true; }
        }
        QVector<QPointF> sum(k, QPointF(0, 0));
        QVector<int> cnt(k, 0);
        for (int i = 0; i < n; ++i) { sum[res.assign[i]] += pts[i]; ++cnt[res.assign[i]]; }
        for (int j = 0; j < k; ++j) if (cnt[j] > 0) c[j] = sum[j] / cnt[j];
        if (!changed) break;
    }
    for (int j = 0; j < k; ++j) res.centers.push_back(QPointF(c[j].x() * sx + mx, c[j].y() * sy + my));
    return res;
}

Grouped aggregate(const DataTable &t, int xCol, int yCol, const QString &agg, bool sortDesc, int topN)
{
    Grouped g;
    if (xCol < 0 || xCol >= t.colCount()) return g;
    const ColType xt = t.columnType(xCol);
    const bool useCount = (agg == "Count") || yCol < 0;

    struct Acc { double sum = 0, mn = 1e300, mx = -1e300; int n = 0; };
    QHash<QString, Acc> acc;
    QStringList order;
    bool monthNames = xt == ColType::Text && t.rowCount() > 0;
    for (const QStringList &r : t.rows) {
        if (xCol >= r.size() || DataTable::isMissing(r[xCol])) continue;
        QString key = r[xCol].trimmed();
        if (xt == ColType::Date) { QDate d; if (!DataTable::parseDate(key, d)) continue; key = d.toString("yyyy-MM"); }
        if (monthNames && DataTable::monthIndex(key) == 0) monthNames = false;
        double v = 0;
        if (!useCount) { if (yCol >= r.size() || !DataTable::parseNumber(r[yCol], v)) continue; }
        if (!acc.contains(key)) order << key;
        Acc &a = acc[key];
        a.sum += v; ++a.n; a.mn = std::min(a.mn, v); a.mx = std::max(a.mx, v);
    }
    if (xt == ColType::Date) { std::sort(order.begin(), order.end()); g.chronological = true; }
    else if (monthNames) {
        std::sort(order.begin(), order.end(), [](const QString &a, const QString &b) { return DataTable::monthIndex(a) < DataTable::monthIndex(b); });
        g.chronological = true;
    }
    for (const QString &k : order) {
        const Acc &a = acc[k];
        double v = a.sum;
        if (useCount) v = a.n;
        else if (agg == "Average") v = a.n ? a.sum / a.n : 0;
        else if (agg == "Min") v = a.mn;
        else if (agg == "Max") v = a.mx;
        g.labels << k; g.values.push_back(v);
    }
    if (sortDesc && !g.chronological) {
        QVector<int> idx(g.labels.size());
        std::iota(idx.begin(), idx.end(), 0);
        std::stable_sort(idx.begin(), idx.end(), [&](int a, int b) { return g.values[a] > g.values[b]; });
        Grouped s;
        for (int i : idx) { s.labels << g.labels[i]; s.values.push_back(g.values[i]); }
        g = s;
    }
    if (topN > 0 && !g.chronological && g.labels.size() > topN) { g.labels = g.labels.mid(0, topN); g.values = g.values.mid(0, topN); }
    return g;
}

} // namespace Analytics
