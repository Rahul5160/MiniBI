#include "ChartWidget.h"
#include "Stats.h"
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <numeric>

static const char *kTypeNames[] = {"Bar", "Line", "Area", "Pie", "Donut", "Scatter", "Histogram", "Box Plot", "Waterfall", "Funnel", "Radar"};

QStringList ChartWidget::typeNames()
{
    QStringList l;
    for (const char *n : kTypeNames) l << n;
    return l;
}

ChartWidget::Type ChartWidget::typeFromName(const QString &name)
{
    const QStringList n = typeNames();
    int i = n.indexOf(name);
    if (i < 0) i = n.indexOf(name.section(' ', 0, 0));
    return i < 0 ? Bar : static_cast<Type>(i);
}

ChartWidget::ChartWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(280, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void ChartWidget::setDark(bool dark)
{
    m_dark = dark;
    m_bg = dark ? QColor(30, 33, 40) : QColor(255, 255, 255);
    m_fg = dark ? QColor(225, 228, 235) : QColor(40, 40, 40);
    m_grid = dark ? QColor(60, 65, 75) : QColor(225, 225, 225);
    update();
}

void ChartWidget::setCategorical(const QStringList &l, const QVector<double> &v) { m_labels = l; m_values = v; update(); }
void ChartWidget::setScatter(const QVector<double> &x, const QVector<double> &y, const QString &xl, const QString &yl)
{ m_x = x; m_y = y; m_xl = xl; m_yl = yl; update(); }
void ChartWidget::setSamples(const QVector<double> &v) { m_values = v; m_labels.clear(); update(); }
void ChartWidget::clearData() { m_labels.clear(); m_values.clear(); m_x.clear(); m_y.clear(); m_forecastFrom = -1; update(); }

QColor ChartWidget::color(int i) const
{
    static const char *pal[] = {"#4C78FF", "#F59F00", "#12B886", "#E8590C", "#9775FA", "#FA5252", "#15AABF", "#82C91E", "#F06595", "#868E96"};
    if (i % 10 == 0) return m_accent;
    return QColor(pal[i % 10]);
}

QImage ChartWidget::renderImage(const QSize &size) const
{
    QImage img(size, QImage::Format_ARGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    paintTo(p, QRect(QPoint(0, 0), size));
    return img;
}

void ChartWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    paintTo(p, rect());
}

static double niceCeil(double v)
{
    if (v <= 0) return 1;
    const double e = std::pow(10.0, std::floor(std::log10(v)));
    const double f = v / e;
    const double nf = f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10;
    return nf * e;
}

static QString compact(double v)
{
    const double a = std::fabs(v);
    if (a >= 1e9) return QString::number(v / 1e9, 'g', 3) + "B";
    if (a >= 1e6) return QString::number(v / 1e6, 'g', 3) + "M";
    if (a >= 1e3) return QString::number(v / 1e3, 'g', 3) + "K";
    return QString::number(v, 'g', 4);
}

double ChartWidget::yPix(const QRect &pr, double v, double lo, double hi) const
{
    return pr.bottom() - (v - lo) / (hi - lo) * pr.height();
}

void ChartWidget::drawYAxis(QPainter &p, const QRect &pr, double lo, double hi) const
{
    p.setPen(QPen(m_grid, 1));
    QFontMetrics fm(p.font());
    for (int i = 0; i <= 5; ++i) {
        const double v = lo + (hi - lo) * i / 5.0;
        const double y = yPix(pr, v, lo, hi);
        p.setPen(QPen(m_grid, 1));
        p.drawLine(QPointF(pr.left(), y), QPointF(pr.right(), y));
        p.setPen(m_fg);
        p.drawText(QRectF(pr.left() - 56, y - 8, 52, 16), Qt::AlignRight | Qt::AlignVCenter, compact(v));
    }
}

void ChartWidget::drawCategoryLabels(QPainter &p, const QRect &pr, int n) const
{
    if (n <= 0) return;
    const double slot = double(pr.width()) / n;
    const int step = std::max(1, int(std::ceil(46.0 / slot)));
    p.setPen(m_fg);
    QFontMetrics fm(p.font());
    for (int i = 0; i < n && i < m_labels.size(); i += step) {
        const QString t = fm.elidedText(m_labels[i], Qt::ElideRight, int(slot * step) - 2);
        p.drawText(QRectF(pr.left() + slot * i, pr.bottom() + 4, slot * step, 18), Qt::AlignHCenter | Qt::AlignTop, t);
    }
}

void ChartWidget::paintTo(QPainter &p, const QRect &r) const
{
    p.setRenderHint(QPainter::Antialiasing, true);
    p.fillRect(r, m_bg);
    QFont f = p.font();
    f.setBold(true); f.setPointSize(11);
    p.setFont(f);
    p.setPen(m_fg);
    p.drawText(QRect(r.left() + 12, r.top() + 6, r.width() - 24, 24), Qt::AlignLeft | Qt::AlignVCenter, m_title);
    f.setBold(false); f.setPointSize(8);
    p.setFont(f);

    const QRect area = r.adjusted(10, 36, -10, -8);
    const QRect pr = area.adjusted(58, 6, -8, -30);        // axis charts का plot rect

    const bool scatter = m_type == Scatter;
    const bool samples = m_type == Histogram || m_type == BoxPlot;
    const bool empty = scatter ? m_x.isEmpty() : (m_values.isEmpty() || (!samples && m_labels.isEmpty()));
    if (empty || pr.width() < 40 || pr.height() < 40) {
        p.setPen(m_fg);
        p.drawText(area, Qt::AlignCenter, "No data to display");
        return;
    }
    switch (m_type) {
    case Bar: drawBar(p, pr); break;
    case Line: drawLine(p, pr, false); break;
    case Area: drawLine(p, pr, true); break;
    case Pie: drawPie(p, area, false); break;
    case Donut: drawPie(p, area, true); break;
    case Scatter: drawScatter(p, pr); break;
    case Histogram: drawHistogram(p, pr); break;
    case BoxPlot: drawBox(p, pr); break;
    case Waterfall: drawWaterfall(p, pr); break;
    case Funnel: drawFunnel(p, area); break;
    case Radar: drawRadar(p, area); break;
    }
}

static void range(const QVector<double> &v, double &lo, double &hi)
{
    const double mn = *std::min_element(v.begin(), v.end());
    const double mx = *std::max_element(v.begin(), v.end());
    lo = mn < 0 ? -niceCeil(-mn) : 0;
    hi = mx > 0 ? niceCeil(mx) : 0;
    if (hi <= lo) hi = lo + 1;
}

void ChartWidget::drawBar(QPainter &p, const QRect &pr) const
{
    double lo, hi; range(m_values, lo, hi);
    drawYAxis(p, pr, lo, hi);
    const int n = m_values.size();
    const double slot = double(pr.width()) / n, bw = std::min(80.0, slot * 0.62);
    const double y0 = yPix(pr, 0, lo, hi);
    for (int i = 0; i < n; ++i) {
        const double x = pr.left() + slot * i + (slot - bw) / 2, y = yPix(pr, m_values[i], lo, hi);
        p.setPen(Qt::NoPen);
        p.setBrush(color(0));
        p.drawRoundedRect(QRectF(x, std::min(y, y0), bw, std::fabs(y0 - y)), 2, 2);
        if (slot > 52) {
            p.setPen(m_fg);
            p.drawText(QRectF(x - 10, std::min(y, y0) - 16, bw + 20, 14), Qt::AlignCenter, compact(m_values[i]));
        }
    }
    drawCategoryLabels(p, pr, n);
}

void ChartWidget::drawLine(QPainter &p, const QRect &pr, bool area) const
{
    double lo, hi; range(m_values, lo, hi);
    drawYAxis(p, pr, lo, hi);
    const int n = m_values.size();
    const double slot = double(pr.width()) / n;
    QVector<QPointF> pts;
    for (int i = 0; i < n; ++i) pts << QPointF(pr.left() + slot * (i + 0.5), yPix(pr, m_values[i], lo, hi));
    if (area && n > 1) {
        QPainterPath path;
        path.moveTo(pts.first().x(), yPix(pr, 0, lo, hi));
        for (const QPointF &pt : pts) path.lineTo(pt);
        path.lineTo(pts.last().x(), yPix(pr, 0, lo, hi));
        path.closeSubpath();
        QColor c = color(0); c.setAlpha(70);
        p.setPen(Qt::NoPen); p.setBrush(c); p.drawPath(path);
    }
    for (int i = 1; i < n; ++i) {
        const bool fc = m_forecastFrom >= 0 && i >= m_forecastFrom;
        QPen pen(fc ? color(1) : color(0), 2.2);
        if (fc) pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        p.drawLine(pts[i - 1], pts[i]);
    }
    p.setPen(Qt::NoPen);
    for (int i = 0; i < n; ++i) {
        p.setBrush(m_forecastFrom >= 0 && i >= m_forecastFrom ? color(1) : color(0));
        if (n <= 60) p.drawEllipse(pts[i], 3.2, 3.2);
    }
    drawCategoryLabels(p, pr, n);
}

void ChartWidget::drawPie(QPainter &p, const QRect &r, bool donut) const
{
    double total = 0;
    for (double v : m_values) if (v > 0) total += v;
    if (total <= 0) { p.setPen(m_fg); p.drawText(r, Qt::AlignCenter, "No positive values"); return; }
    const int side = std::min(int(r.width() * 0.62), r.height()) - 4;
    const QRect pie(r.left() + 6, r.top() + (r.height() - side) / 2, side, side);
    int start = 90 * 16;
    p.setPen(QPen(m_bg, 1.5));
    for (int i = 0; i < m_values.size(); ++i) {
        if (m_values[i] <= 0) continue;
        const int span = int(-m_values[i] / total * 360.0 * 16.0);
        p.setBrush(color(i));
        p.drawPie(pie, start, span);
        start += span;
    }
    if (donut) {
        p.setBrush(m_bg); p.setPen(Qt::NoPen);
        const int h = side * 55 / 100;
        p.drawEllipse(QRect(pie.center().x() - h / 2, pie.center().y() - h / 2, h, h));
    }
    // legend
    int y = r.top() + 8;
    const int lx = pie.right() + 18;
    QFontMetrics fm(p.font());
    for (int i = 0; i < m_values.size() && y < r.bottom() - 12; ++i) {
        if (m_values[i] <= 0) continue;
        p.setPen(Qt::NoPen); p.setBrush(color(i));
        p.drawRoundedRect(QRect(lx, y + 2, 10, 10), 2, 2);
        p.setPen(m_fg);
        const QString txt = QString("%1  (%2%)").arg(i < m_labels.size() ? m_labels[i] : "").arg(m_values[i] / total * 100.0, 0, 'f', 1);
        p.drawText(QRect(lx + 16, y, std::max(10, r.right() - lx - 18), 14), Qt::AlignLeft | Qt::AlignVCenter,
                   fm.elidedText(txt, Qt::ElideRight, std::max(10, r.right() - lx - 18)));
        y += 18;
    }
}

void ChartWidget::drawScatter(QPainter &p, const QRect &pr) const
{
    const double xmin = *std::min_element(m_x.begin(), m_x.end()), xmax = *std::max_element(m_x.begin(), m_x.end());
    double ymin = *std::min_element(m_y.begin(), m_y.end()), ymax = *std::max_element(m_y.begin(), m_y.end());
    const double xs = (xmax - xmin) == 0 ? 1 : (xmax - xmin);
    double ys = ymax - ymin;
    if (ys == 0) { ymin -= 1; ymax += 1; ys = 2; }
    const double lo = ymin - ys * 0.05, hi = ymax + ys * 0.05;
    drawYAxis(p, pr, lo, hi);
    p.setPen(m_fg);
    for (int i = 0; i <= 5; ++i) {
        const double v = xmin + xs * i / 5.0;
        const double x = pr.left() + pr.width() * i / 5.0;
        p.drawText(QRectF(x - 30, pr.bottom() + 4, 60, 14), Qt::AlignHCenter, compact(v));
    }
    p.drawText(QRect(pr.left(), pr.bottom() + 17, pr.width(), 14), Qt::AlignHCenter, m_xl + "  vs  " + m_yl);
    QColor c = color(0); c.setAlpha(150);
    p.setPen(Qt::NoPen); p.setBrush(c);
    for (int i = 0; i < m_x.size() && i < m_y.size(); ++i)
        p.drawEllipse(QPointF(pr.left() + (m_x[i] - xmin) / xs * pr.width(), yPix(pr, m_y[i], lo, hi)), 3.5, 3.5);
}

void ChartWidget::drawHistogram(QPainter &p, const QRect &pr) const
{
    const int n = m_values.size();
    const double mn = *std::min_element(m_values.begin(), m_values.end()), mx = *std::max_element(m_values.begin(), m_values.end());
    const int bins = std::clamp(int(std::ceil(std::log2(double(n)) + 1)), 5, 30);        // Sturges
    const double w = (mx - mn) == 0 ? 1 : (mx - mn) / bins;
    QVector<double> cnt(bins, 0);
    for (double v : m_values) cnt[std::min(bins - 1, int((v - mn) / w))] += 1;
    double lo, hi; range(cnt, lo, hi);
    drawYAxis(p, pr, lo, hi);
    const double bw = double(pr.width()) / bins;
    p.setPen(QPen(m_bg, 1)); p.setBrush(color(2));
    for (int i = 0; i < bins; ++i)
        p.drawRect(QRectF(pr.left() + bw * i, yPix(pr, cnt[i], lo, hi), bw, yPix(pr, 0, lo, hi) - yPix(pr, cnt[i], lo, hi)));
    p.setPen(m_fg);
    for (int i = 0; i <= bins; i += std::max(1, bins / 6))
        p.drawText(QRectF(pr.left() + bw * i - 35, pr.bottom() + 4, 70, 14), Qt::AlignHCenter, compact(mn + w * i));
}

void ChartWidget::drawBox(QPainter &p, const QRect &pr) const
{
    const double q1 = Stats::percentile(m_values, 25), q2 = Stats::percentile(m_values, 50), q3 = Stats::percentile(m_values, 75);
    const double iqr = q3 - q1, fl = q1 - 1.5 * iqr, fh = q3 + 1.5 * iqr;
    double wl = q3, wh = q1;
    QVector<double> outs;
    for (double v : m_values) { if (v < fl || v > fh) outs << v; else { wl = std::min(wl, v); wh = std::max(wh, v); } }
    wl = std::min(wl, q1); wh = std::max(wh, q3);
    double lo = *std::min_element(m_values.begin(), m_values.end()), hi = *std::max_element(m_values.begin(), m_values.end());
    const double pad = (hi - lo) == 0 ? 1 : (hi - lo) * 0.08;
    lo -= pad; hi += pad;
    drawYAxis(p, pr, lo, hi);
    const double cx = pr.center().x(), bw = std::min(120, pr.width() / 3);
    p.setPen(QPen(m_fg, 1.6));
    p.drawLine(QPointF(cx, yPix(pr, wl, lo, hi)), QPointF(cx, yPix(pr, wh, lo, hi)));
    p.drawLine(QPointF(cx - bw / 4, yPix(pr, wl, lo, hi)), QPointF(cx + bw / 4, yPix(pr, wl, lo, hi)));
    p.drawLine(QPointF(cx - bw / 4, yPix(pr, wh, lo, hi)), QPointF(cx + bw / 4, yPix(pr, wh, lo, hi)));
    QColor c = color(4); c.setAlpha(170);
    p.setBrush(c);
    p.drawRect(QRectF(cx - bw / 2, yPix(pr, q3, lo, hi), bw, yPix(pr, q1, lo, hi) - yPix(pr, q3, lo, hi)));
    p.setPen(QPen(m_fg, 2.4));
    p.drawLine(QPointF(cx - bw / 2, yPix(pr, q2, lo, hi)), QPointF(cx + bw / 2, yPix(pr, q2, lo, hi)));
    p.setPen(Qt::NoPen); p.setBrush(color(5));
    for (double o : outs) p.drawEllipse(QPointF(cx, yPix(pr, o, lo, hi)), 3.5, 3.5);
    p.setPen(m_fg);
    p.drawText(QRect(pr.left(), pr.bottom() + 6, pr.width(), 14), Qt::AlignHCenter,
               QString("Q1 %1 | Median %2 | Q3 %3 | Outliers %4").arg(compact(q1), compact(q2), compact(q3)).arg(outs.size()));
}

void ChartWidget::drawWaterfall(QPainter &p, const QRect &pr) const
{
    QVector<double> start, end;
    double run = 0;
    for (double v : m_values) { start << run; run += v; end << run; }
    start << 0; end << run;                                // final total
    QVector<double> all = start + end;
    double lo = std::min(0.0, *std::min_element(all.begin(), all.end()));
    double hi = std::max(0.0, *std::max_element(all.begin(), all.end()));
    hi = hi > 0 ? niceCeil(hi) : 0; if (lo < 0) lo = -niceCeil(-lo);
    if (hi <= lo) hi = lo + 1;
    drawYAxis(p, pr, lo, hi);
    const int n = start.size();
    const double slot = double(pr.width()) / n, bw = std::min(70.0, slot * 0.6);
    QStringList labs = m_labels; labs << "Total";
    for (int i = 0; i < n; ++i) {
        const bool total = i == n - 1;
        const double a = yPix(pr, start[i], lo, hi), b = yPix(pr, end[i], lo, hi);
        p.setPen(Qt::NoPen);
        p.setBrush(total ? color(0) : (end[i] >= start[i] ? color(2) : color(5)));
        p.drawRect(QRectF(pr.left() + slot * i + (slot - bw) / 2, std::min(a, b), bw, std::max(1.0, std::fabs(a - b))));
    }
    p.setPen(m_fg);
    QFontMetrics fm(p.font());
    const int step = std::max(1, int(std::ceil(46.0 / slot)));
    for (int i = 0; i < n; i += step)
        p.drawText(QRectF(pr.left() + slot * i, pr.bottom() + 4, slot * step, 18), Qt::AlignHCenter, fm.elidedText(labs[i], Qt::ElideRight, int(slot * step) - 2));
}

void ChartWidget::drawFunnel(QPainter &p, const QRect &r) const
{
    QVector<int> idx(m_values.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(), [&](int a, int b) { return m_values[a] > m_values[b]; });
    const int n = std::min<int>(idx.size(), 8);
    const double mx = m_values[idx[0]] <= 0 ? 1 : m_values[idx[0]];
    const double rowH = double(r.height()) / n;
    for (int k = 0; k < n; ++k) {
        const int i = idx[k];
        const double w = std::max(40.0, r.width() * 0.92 * std::max(0.0, m_values[i]) / mx);
        const QRectF bar(r.center().x() - w / 2, r.top() + rowH * k + 2, w, rowH - 4);
        p.setPen(Qt::NoPen); p.setBrush(color(k));
        p.drawRoundedRect(bar, 3, 3);
        p.setPen(Qt::white);
        QFontMetrics fm(p.font());
        p.drawText(bar, Qt::AlignCenter, fm.elidedText(QString("%1: %2").arg(i < m_labels.size() ? m_labels[i] : "", compact(m_values[i])), Qt::ElideRight, int(w) - 6));
    }
}

void ChartWidget::drawRadar(QPainter &p, const QRect &r) const
{
    const int n = std::min<int>(m_values.size(), 12);
    if (n < 3) { p.setPen(m_fg); p.drawText(r, Qt::AlignCenter, "Radar के लिए कम से कम 3 categories चाहिए"); return; }
    const double mx = std::max(1e-9, *std::max_element(m_values.begin(), m_values.begin() + n));
    const QPointF c = r.center();
    const double R = std::min(r.width(), r.height()) / 2.0 - 26;
    const double PI = 3.14159265358979323846;
    p.setBrush(Qt::NoBrush);
    for (int ring = 1; ring <= 4; ++ring) {
        QPolygonF poly;
        for (int i = 0; i < n; ++i) { const double a = -PI / 2 + 2 * PI * i / n; poly << QPointF(c.x() + R * ring / 4 * std::cos(a), c.y() + R * ring / 4 * std::sin(a)); }
        p.setPen(QPen(m_grid, 1)); p.drawPolygon(poly);
    }
    QPolygonF data;
    for (int i = 0; i < n; ++i) {
        const double a = -PI / 2 + 2 * PI * i / n;
        p.setPen(QPen(m_grid, 1)); p.drawLine(c, QPointF(c.x() + R * std::cos(a), c.y() + R * std::sin(a)));
        const double rr = R * std::max(0.0, m_values[i]) / mx;
        data << QPointF(c.x() + rr * std::cos(a), c.y() + rr * std::sin(a));
        p.setPen(m_fg);
        p.drawText(QRectF(c.x() + (R + 14) * std::cos(a) - 40, c.y() + (R + 12) * std::sin(a) - 8, 80, 16), Qt::AlignCenter,
                   QFontMetrics(p.font()).elidedText(i < m_labels.size() ? m_labels[i] : "", Qt::ElideRight, 80));
    }
    QColor fill = color(0); fill.setAlpha(80);
    p.setPen(QPen(color(0), 2)); p.setBrush(fill); p.drawPolygon(data);
}
