#pragma once
#include "DataTable.h"
#include <QPair>

// "AI" शुरुआत में पूरी तरह C++ statistical rules से चलता है (offline, कोई model नहीं)।
namespace AiInsights {
struct Answer {
    QString html;
    QString chart;              // Bar / Line / Pie / Histogram / Scatter ...
    QStringList labels;
    QVector<double> values;
};

QString autoAnalyze(const DataTable &t);                                  // HTML summary + insights
QString recommendChart(const DataTable &t, int xCol, int yCol);          // Smart Chart
QVector<QPair<QString, QString>> kpis(const DataTable &t);               // Smart KPI suggestions
Answer answer(const DataTable &t, const QString &question);              // Natural-language query (English + थोड़ी Hindi)
int firstMeasure(const DataTable &t, int skip = -1);                      // पहला numeric non-id column
int firstDimension(const DataTable &t, int skip = -1);                    // पहला category/date column
}
