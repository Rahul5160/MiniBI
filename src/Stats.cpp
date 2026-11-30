#include "Stats.h"
#include <QHash>
#include <algorithm>
#include <cmath>
#include <map>

namespace Stats {

double sum(const QVector<double> &v) { double s = 0; for (double x : v) s += x; return s; }
double mean(const QVector<double> &v) { return v.isEmpty() ? 0.0 : sum(v) / v.size(); }

double percentile(const QVector<double> &v, double p)
{
    if (v.isEmpty()) return 0.0;
    QVector<double> s = v;
    std::sort(s.begin(), s.end());
    const double pos = std::clamp(p, 0.0, 100.0) / 100.0 * (s.size() - 1);
    const int lo = static_cast<int>(std::floor(pos));
    const int hi = static_cast<int>(std::ceil(pos));
    return s[lo] + (s[hi] - s[lo]) * (pos - lo);
}

double median(const QVector<double> &v) { return percentile(v, 50.0); }

double mode(const QVector<double> &v)
{
    if (v.isEmpty()) return 0.0;
    std::map<double, int> cnt;
    for (double x : v) ++cnt[x];
    double best = v[0]; int bc = 0;
    for (const auto &kv : cnt)
        if (kv.second > bc) { bc = kv.second; best = kv.first; }
    return best;
}

double variance(const QVector<double> &v)
{
    if (v.size() < 2) return 0.0;
    const double m = mean(v);
    double s = 0;
    for (double x : v) s += (x - m) * (x - m);
    return s / (v.size() - 1);
}
double stddev(const QVector<double> &v) { return std::sqrt(variance(v)); }

double covariance(const QVector<double> &x, const QVector<double> &y)
{
    const int n = std::min(x.size(), y.size());
    if (n < 2) return 0.0;
    double mx = 0, my = 0;
    for (int i = 0; i < n; ++i) { mx += x[i]; my += y[i]; }
    mx /= n; my /= n;
    double s = 0;
    for (int i = 0; i < n; ++i) s += (x[i] - mx) * (y[i] - my);
    return s / (n - 1);
}

double correlation(const QVector<double> &x, const QVector<double> &y)
{
    const int n = std::min(x.size(), y.size());
    if (n < 2) return 0.0;
    QVector<double> a = x.mid(0, n), b = y.mid(0, n);
    const double sx = stddev(a), sy = stddev(b);
    if (sx == 0 || sy == 0) return 0.0;
    return covariance(a, b) / (sx * sy);
}

Summary summarize(const QVector<double> &v)
{
    Summary s;
    s.count = v.size();
    if (v.isEmpty()) return s;
    s.sum = sum(v); s.mean = mean(v); s.median = median(v); s.mode = mode(v);
    s.variance = variance(v); s.stddev = std::sqrt(s.variance);
    s.min = *std::min_element(v.begin(), v.end());
    s.max = *std::max_element(v.begin(), v.end());
    s.q1 = percentile(v, 25); s.q3 = percentile(v, 75); s.p90 = percentile(v, 90);
    return s;
}

QVector<QPair<QString, int>> frequency(const QStringList &values)
{
    QHash<QString, int> cnt;
    QStringList order;
    for (const QString &s : values) {
        const QString k = s.trimmed();
        if (!cnt.contains(k)) order << k;
        ++cnt[k];
    }
    QVector<QPair<QString, int>> out;
    for (const QString &k : order) out.push_back({k, cnt[k]});
    std::stable_sort(out.begin(), out.end(), [](const auto &a, const auto &b) { return a.second > b.second; });
    return out;
}

QString fmtNum(double v, bool money)
{
    const bool neg = v < 0;
    v = std::fabs(v);
    const bool whole = std::fabs(v - std::round(v)) < 0.005;
    const QString s = QString::number(v, 'f', whole ? 0 : 2);
    QString ip = s.section('.', 0, 0);
    const QString fp = s.contains('.') ? s.section('.', 1) : QString();
    QString out;
    if (ip.size() > 3) {
        const QString last3 = ip.right(3);
        QString rest = ip.left(ip.size() - 3), g;
        while (rest.size() > 2) { g = "," + rest.right(2) + g; rest.chop(2); }
        out = rest + g + "," + last3;
    } else out = ip;
    if (!fp.isEmpty()) out += "." + fp;
    return QString(neg ? "-" : "") + (money ? QString(QChar(0x20B9)) : QString()) + out;
}

} // namespace Stats
