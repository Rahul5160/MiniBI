#pragma once
#include "ChartWidget.h"
#include "DataTable.h"
#include <QAbstractTableModel>
#include <QMainWindow>
#include <functional>
#include <memory>
#include <vector>

class QCheckBox;
class QCloseEvent;
class QDragEnterEvent;
class QDropEvent;
class QProgressBar;
class QSortFilterProxyModel;
class QComboBox;
class QFileSystemWatcher;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QStackedWidget;
class QTableView;
class QTableWidget;
class QTextBrowser;
class QTextEdit;

struct Dataset {
    DataTable table;
    QVector<DataTable> undo, redo;
    QString path;
};

class DataModel : public QAbstractTableModel
{
public:
    explicit DataModel(QObject *parent = nullptr) : QAbstractTableModel(parent) {}
    void setTable(const DataTable *t);
    int rowCount(const QModelIndex &p = {}) const override { return (p.isValid() || !m_t) ? 0 : m_t->rowCount(); }
    int columnCount(const QModelIndex &p = {}) const override { return (p.isValid() || !m_t) ? 0 : m_t->colCount(); }
    QVariant data(const QModelIndex &i, int role) const override;
    QVariant headerData(int s, Qt::Orientation o, int role) const override;

private:
    const DataTable *m_t = nullptr;
    QVector<int> m_types;      // column type cache (हर refresh पर एक बार compute)
};

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    MainWindow();

protected:
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void closeEvent(QCloseEvent *e) override;

private:
    // pages
    QWidget *buildHome();
    QWidget *buildData();
    QWidget *buildTransform();
    QWidget *buildAnalysis();
    QWidget *buildViz();
    QWidget *buildDashboard();
    QWidget *buildAi();
    QWidget *buildReports();
    QWidget *buildDatabase();
    QWidget *buildSettings();
    void buildMenus();

    // data
    Dataset *cur();
    void addDataset(const DataTable &t, const QString &path);
    void importFiles(const QStringList &paths);
    void importFile(const QString &path);
    void reloadDataset(int idx);
    void openSample();
    void applyChange(const QString &what, const std::function<QString(DataTable &)> &fn);
    void undo();
    void redo();
    int pickColumn(const QString &title, bool allowAll);
    void saveProject();
    void openProject();
    void addRecent(const QString &path);
    void loadRecent();

    // refresh
    void refreshAll();
    void updateStats();
    void updateViz();
    void updateDashboard();
    void smartChart();
    void applyDefaults();
    DataTable dashboardTable() const;
    void runAdvanced(int which);
    void askAi();
    void runAutoAnalysis();
    void applyTheme(bool dark);
    void setAccent(const QString &name);
    void buildToolbar();
    void refreshVisible();
    void setBusy(bool on, const QString &msg = QString());

    // export / db
    QString reportHtml(int templ) const;
    void exportPdf();
    void exportCsv();
    void exportChartPng(ChartWidget *c);
    bool saveSqlite(const QString &path, const QString &tableName, QString *err);
    QStringList listSqliteTables(const QString &path, QString *err);
    bool loadSqliteTable(const QString &path, const QString &tableName, DataTable &out, QString *err);

    QListWidget *nav = nullptr;
    QStackedWidget *pages = nullptr;
    std::vector<std::unique_ptr<Dataset>> datasets;
    int curIdx = -1;
    DataModel *model = nullptr;
    QFileSystemWatcher *watcher = nullptr;
    bool dark = false;
    QVector<ChartWidget *> allCharts;

    QListWidget *recentList = nullptr;
    QComboBox *datasetCombo = nullptr;
    QLabel *dataInfo = nullptr;
    QCheckBox *autoRefresh = nullptr;
    QTableView *dataView = nullptr, *transformView = nullptr;

    QTableWidget *statsTable = nullptr, *matrixTable = nullptr, *freqTable = nullptr;
    QComboBox *matrixMode = nullptr, *freqCol = nullptr, *advY = nullptr, *advX = nullptr, *advGroup = nullptr;
    QSpinBox *advN = nullptr;
    QTextBrowser *advOut = nullptr;
    ChartWidget *advChart = nullptr;

    QComboBox *vizType = nullptr, *vizX = nullptr, *vizY = nullptr, *vizAgg = nullptr;
    ChartWidget *vizChart = nullptr;

    QHBoxLayout *kpiLay = nullptr;
    ChartWidget *dash[4] = {nullptr, nullptr, nullptr, nullptr};
    QComboBox *dashFilterCol = nullptr, *dashFilterVal = nullptr;
    QWidget *dashPage = nullptr;

    QLineEdit *aiQuery = nullptr;
    QTextBrowser *aiOut = nullptr;
    ChartWidget *aiChart = nullptr;

    QComboBox *reportTemplate = nullptr;
    QTextBrowser *reportPreview = nullptr;

    QLineEdit *dbPath = nullptr;
    QListWidget *dbTables = nullptr;

    QCheckBox *autoAnalyzeOnImport = nullptr;
    QCheckBox *darkBox = nullptr;
    QSortFilterProxyModel *proxy = nullptr;
    QLineEdit *dataSearch = nullptr;
    QProgressBar *busyBar = nullptr;
    QLabel *statusInfo = nullptr;
    QString accentName = "Blue";
    int busyCount = 0;
    bool dirtyStats = true, dirtyViz = true, dirtyDash = true;   // lazy refresh flags
};
