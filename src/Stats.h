#pragma once
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>

namespace Stats {
struct Summary {
    int count = 0;
    double sum = 0, mean = 0, median = 0, mode = 0, stddev = 0, variance = 0;
    double min = 0, max = 0, q1 = 0, q3 = 0, p90 = 0;
};

double sum(const QVector<double> &v);
double mean(const QVector<double> &v);
double median(const QVector<double> &v);
double mode(const QVector<double> &v);
double variance(const QVector<double> &v);      // sample variance (n-1)
double stddev(const QVector<double> &v);
double percentile(const QVector<double> &v, double p);   // p = 0..100
double covariance(const QVector<double> &x, const QVector<double> &y);
double correlation(const QVector<double> &x, const QVector<double> &y);
Summary summarize(const QVector<double> &v);
QVector<QPair<QString, int>> frequency(const QStringList &values);   // count के हिसाब से descending

// 5,50,000 जैसा Indian grouping; money=true पर ₹ prefix
QString fmtNum(double v, bool money = false);
}
