#pragma once
#include "DataTable.h"

namespace CsvIO {
QVector<QStringList> parse(const QString &text, QChar delim);
bool readDelimited(const QString &path, DataTable &out, QString *err);   // CSV / TXT / TSV
bool readJson(const QString &path, DataTable &out, QString *err);
bool writeCsv(const DataTable &t, const QString &path, QString *err, bool utf8Bom = true);
}
