#pragma once
#include "DataTable.h"
#include <QPointF>

// Advanced analytics: regression, forecast, outliers, growth, ABC, clustering, group-by
namespace Analytics {
struct Regression { double slope = 0, intercept = 0, r2 = 0; };
Regression linearRegression(const QVector<double> &x, const QVector<double> &y);
QVector<double> forecast(const QVector<double> &y, int periods);       // linear trend पर आधारित
QVector<double> movingAverage(const QVector<double> &y, int window);
QVector<int> outliersIQR(const QVector<double> &v, double k = 1.5);   // outlier indices
QVector<double> growthPct(const QVector<double> &v);                  // period-over-period %

struct AbcItem { QString label; double value; double cumPct; QChar cls; };
QVector<AbcItem> abcAnalysis(const QStringList &labels, const QVector<double> &values);

struct KMeansResult { QVector<int> assign; QVector<QPointF> centers; };
KMeansResult kmeans(const QVector<double> &x, const QVector<double> &y, int k, int iterations = 50);

struct Grouped { QStringList labels; QVector<double> values; bool chronological = false; };
// agg: Sum / Average / Count / Min / Max. yCol = -1 -> Count.
// Date column -> month (yyyy-MM) में group, month-name column -> calendar order.
Grouped aggregate(const DataTable &t, int xCol, int yCol, const QString &agg, bool sortDesc, int topN);
}
