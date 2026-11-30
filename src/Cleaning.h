#pragma once
#include "DataTable.h"

// Power Query जैसे data cleaning operations. col = -1 का मतलब "सभी columns".
namespace Cleaning {
int removeDuplicates(DataTable &t);
int removeEmptyRows(DataTable &t);
int removeEmptyColumns(DataTable &t);
int trimSpaces(DataTable &t);
int replaceValues(DataTable &t, int col, const QString &from, const QString &to, bool contains);
int removeNullRows(DataTable &t, int col);
int fillMissing(DataTable &t, int col, const QString &mode, const QString &custom);  // Mean/Median/Mode/Zero/Previous/Custom
int removeSpecialChars(DataTable &t, int col);
bool renameColumn(DataTable &t, int col, const QString &name);
void sortBy(DataTable &t, int col, bool ascending);
int filterRows(DataTable &t, int col, const QString &op, const QString &value);     // = != > < >= <= contains
bool splitColumn(DataTable &t, int col, const QString &delim);
bool mergeColumns(DataTable &t, int a, int b, const QString &sep, const QString &newName);
int convertType(DataTable &t, int col, const QString &type);                         // Number / Date / Text
bool dropColumn(DataTable &t, int col);
}
