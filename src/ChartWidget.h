#pragma once
#include <QImage>
#include <QWidget>

// QPainter से बना custom chart widget (कोई external chart library नहीं)
class ChartWidget : public QWidget
{
    Q_OBJECT
public:
    enum Type { Bar, Line, Area, Pie, Donut, Scatter, Histogram, BoxPlot, Waterfall, Funnel, Radar };
    explicit ChartWidget(QWidget *parent = nullptr);

    static QStringList typeNames();
    static Type typeFromName(const QString &name);

    void setType(Type t) { m_type = t; update(); }
    Type type() const { return m_type; }
    void setTitle(const QString &t) { m_title = t; update(); }
    void setCategorical(const QStringList &labels, const QVector<double> &values);
    void setScatter(const QVector<double> &x, const QVector<double> &y, const QString &xl, const QString &yl);
    void setSamples(const QVector<double> &v);
    void setForecastFrom(int index) { m_forecastFrom = index; update(); }   // Line/Area में इस index के बाद dashed
    void setDark(bool dark);
    void setAccent(const QColor &c) { m_accent = c; update(); }
    void clearData();
    QImage renderImage(const QSize &size) const;

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void paintTo(QPainter &p, const QRect &r) const;
    void drawYAxis(QPainter &p, const QRect &pr, double lo, double hi) const;
    double yPix(const QRect &pr, double v, double lo, double hi) const;
    void drawCategoryLabels(QPainter &p, const QRect &pr, int n) const;
    void drawBar(QPainter &p, const QRect &pr) const;
    void drawLine(QPainter &p, const QRect &pr, bool area) const;
    void drawPie(QPainter &p, const QRect &r, bool donut) const;
    void drawScatter(QPainter &p, const QRect &pr) const;
    void drawHistogram(QPainter &p, const QRect &pr) const;
    void drawBox(QPainter &p, const QRect &pr) const;
    void drawWaterfall(QPainter &p, const QRect &pr) const;
    void drawFunnel(QPainter &p, const QRect &r) const;
    void drawRadar(QPainter &p, const QRect &r) const;
    QColor color(int i) const;

    Type m_type = Bar;
    QString m_title;
    QStringList m_labels;
    QVector<double> m_values, m_x, m_y;
    QString m_xl, m_yl;
    int m_forecastFrom = -1;
    bool m_dark = false;
    QColor m_accent{0x4C, 0x78, 0xFF};
    QColor m_bg{255, 255, 255}, m_fg{40, 40, 40}, m_grid{225, 225, 225};
};
