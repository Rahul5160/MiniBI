#include "MainWindow.h"
#include "AiInsights.h"
#include "Analytics.h"
#include "Cleaning.h"
#include "CsvIO.h"
#include "Stats.h"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMarginsF>
#include <QMenuBar>
#include <QMessageBox>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QProgressBar>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QToolBar>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QCloseEvent>
#include <QMimeData>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrent>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QTableWidget>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextEdit>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

// ---------------------------------------------------------------- DataModel
void DataModel::setTable(const DataTable *t)
{
    beginResetModel();
    m_t = t;
    m_types.clear();
    if (t) for (int c = 0; c < t->colCount(); ++c) m_types << int(t->columnType(c));
    endResetModel();
}

QVariant DataModel::data(const QModelIndex &i, int role) const
{
    if (!m_t || !i.isValid()) return {};
    const QStringList &r = m_t->rows[i.row()];
    const QString s = i.column() < r.size() ? r[i.column()] : QString();
    const bool num = i.column() < m_types.size() && m_types[i.column()] == int(ColType::Number);
    switch (role) {
    case Qt::DisplayRole:
    case Qt::EditRole: return s;
    case Qt::TextAlignmentRole: return num ? int(Qt::AlignRight | Qt::AlignVCenter) : int(Qt::AlignLeft | Qt::AlignVCenter);
    case Qt::UserRole: {            // numeric sort key
        double d;
        if (num && DataTable::parseNumber(s, d)) return d;
        return s;
    }
    default: return {};
    }
}

QVariant DataModel::headerData(int s, Qt::Orientation o, int role) const
{
    if (!m_t) return {};
    if (o == Qt::Vertical) return role == Qt::DisplayRole ? QVariant(s + 1) : QVariant();
    if (s >= m_t->colCount()) return {};
    const int ty = s < m_types.size() ? m_types[s] : 0;
    if (role == Qt::DisplayRole) return QString(ty == int(ColType::Number) ? "# " : ty == int(ColType::Date) ? "◷ " : "Aa ") + m_t->headers[s];
    if (role == Qt::ToolTipRole)
        return QString("%1 - %2").arg(m_t->headers[s], ty == int(ColType::Number) ? "Number" : ty == int(ColType::Date) ? "Date" : "Text");
    return {};
}

// ---------------------------------------------------------------- helpers
static void fillCombo(QComboBox *cb, const QStringList &items)
{
    const QString curText = cb->currentText();
    QSignalBlocker b(cb);
    cb->clear();
    cb->addItems(items);
    const int i = items.indexOf(curText);
    if (i >= 0) cb->setCurrentIndex(i);
}

static QPushButton *mkBtn(const QString &text, QObject *ctx, const std::function<void()> &fn)
{
    auto *b = new QPushButton(text);
    QObject::connect(b, &QPushButton::clicked, ctx, [fn] { fn(); });
    return b;
}

static void paired(const DataTable &t, int xc, int yc, QVector<double> &xs, QVector<double> &ys)
{
    for (const QStringList &r : t.rows) {
        double a, b;
        if (xc < r.size() && yc < r.size() && DataTable::parseNumber(r[xc], a) && DataTable::parseNumber(r[yc], b)) { xs << a; ys << b; }
    }
}

static DataTable makeSample()
{
    DataTable t;
    t.name = "Sample_Sales_2025";
    t.headers = {"Order ID", "Date", "Month", "Region", "Product", "Category", "Quantity", "Revenue", "Profit"};
    static const QStringList regions = {"North", "South", "East", "West"};
    static const QStringList months = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    struct P { const char *n, *c; double price; };
    static const P prods[] = {{"Laptop", "Electronics", 55000}, {"Phone", "Electronics", 22000}, {"Headphones", "Accessories", 3500},
                              {"Desk", "Furniture", 9000}, {"Chair", "Furniture", 6500}, {"Monitor", "Electronics", 14000}};
    quint32 seed = 12345;
    auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / double(1 << 24); };
    int id = 1000;
    for (int m = 1; m <= 12; ++m)
        for (int k = 0; k < 20; ++k) {
            const QDate d(2025, m, 1 + int(rnd() * 27));
            const int p = int(rnd() * 6), q = 1 + int(rnd() * 5);
            const double season = 1.0 + m * 0.01 + (m >= 10 ? 0.35 : 0) + (m == 12 ? 0.25 : 0);
            const double rev = std::round(prods[p].price * q * season * (0.9 + rnd() * 0.2));
            const double profit = std::round(rev * (0.12 + rnd() * 0.18));
            t.rows.push_back({QString::number(id++), d.toString("yyyy-MM-dd"), months[m - 1], regions[int(rnd() * 4)], prods[p].n, prods[p].c,
                              QString::number(q), QString::number(rev, 'f', 0), QString::number(profit, 'f', 0)});
        }
    return t;
}

// ---------------------------------------------------------------- ctor / theme
MainWindow::MainWindow()
{
    setWindowTitle("MiniBI – Personal Business Intelligence & Data Analytics");
    resize(1380, 840);
    model = new DataModel(this);
    watcher = new QFileSystemWatcher(this);
    connect(watcher, &QFileSystemWatcher::fileChanged, this, [this](const QString &path) {
        if (!autoRefresh || !autoRefresh->isChecked()) return;
        for (size_t i = 0; i < datasets.size(); ++i)
            if (datasets[i]->path == path) reloadDataset(int(i));
        if (QFile::exists(path) && !watcher->files().contains(path)) watcher->addPath(path);
    });

    auto *central = new QWidget;
    auto *h = new QHBoxLayout(central);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    nav = new QListWidget;
    nav->setObjectName("nav");
    nav->setFixedWidth(172);
    nav->addItems({"🏠  Home", "📂  Data", "🧹  Transform", "📊  Analysis", "📈  Visualization", "🧩  Dashboard",
                   "🤖  AI Insights", "📄  Reports", "🗄  Database", "⚙  Settings"});
    pages = new QStackedWidget;
    pages->addWidget(buildHome());
    pages->addWidget(buildData());
    pages->addWidget(buildTransform());
    pages->addWidget(buildAnalysis());
    pages->addWidget(buildViz());
    pages->addWidget(buildDashboard());
    pages->addWidget(buildAi());
    pages->addWidget(buildReports());
    pages->addWidget(buildDatabase());
    pages->addWidget(buildSettings());
    connect(nav, &QListWidget::currentRowChanged, this, [this](int i) {
        pages->setCurrentIndex(i);
        refreshVisible();
        if (i == 7 && reportPreview) reportPreview->setHtml(reportHtml(reportTemplate->currentIndex()));
    });
    auto *side = new QWidget;
    side->setObjectName("side");
    side->setFixedWidth(172);
    auto *sv = new QVBoxLayout(side);
    sv->setContentsMargins(0, 0, 0, 0);
    sv->setSpacing(0);
    auto *logo = new QLabel("<span style='font-size:18pt;font-weight:700;color:white'>Mini</span><span style='font-size:18pt;font-weight:700;color:#74c0fc'>BI</span><br><span style='font-size:8pt;color:#8f9bb5'>Analytics Platform</span>");
    logo->setObjectName("logo");
    logo->setContentsMargins(16, 16, 0, 12);
    sv->addWidget(logo);
    sv->addWidget(nav, 1);
    h->addWidget(side);
    h->addWidget(pages, 1);
    setCentralWidget(central);
    setAcceptDrops(true);
    buildMenus();
    buildToolbar();
    busyBar = new QProgressBar;
    busyBar->setRange(0, 0);
    busyBar->setMaximumWidth(120);
    busyBar->setTextVisible(false);
    busyBar->hide();
    statusInfo = new QLabel("No dataset");
    statusBar()->addPermanentWidget(busyBar);
    statusBar()->addPermanentWidget(statusInfo);
    loadRecent();

    QSettings s;
    restoreGeometry(s.value("geometry").toByteArray());
    accentName = s.value("accent", "Blue").toString();
    dark = s.value("dark", false).toBool();
    applyTheme(dark);
    nav->setCurrentRow(0);
    statusBar()->showMessage("Ready - फ़ाइल यहाँ drag & drop करें, या Sample Dataset load करें");
}

void MainWindow::applyTheme(bool d)
{
    dark = d;
    const QString light = R"(
        QMainWindow, QWidget { background:#f5f6fa; color:#1f2430; font-size:10pt; }
        #side, #logo { background:#1f2a44; }
        QToolBar { background:white; border-bottom:1px solid #d0d5e2; spacing:6px; padding:3px; }
        QToolButton { padding:5px 10px; border-radius:5px; background:transparent; color:#1f2430; }
        QToolButton:hover { background:#e9ecf5; }
        QProgressBar { border:none; background:#dfe3ee; height:8px; border-radius:4px; }
        QProgressBar::chunk { background:#3b5bdb; border-radius:4px; }
        #nav { background:#1f2a44; color:#cfd6e6; border:none; outline:0; font-size:11pt; }
        #nav::item { padding:13px 14px; } #nav::item:selected { background:#3b5bdb; color:white; }
        QPushButton { background:#3b5bdb; color:white; border:none; border-radius:5px; padding:6px 12px; }
        QPushButton:hover { background:#4c6ef5; }
        QTableView, QTableWidget, QTextBrowser, QTextEdit, QLineEdit, QComboBox, QSpinBox, QListWidget { background:white; border:1px solid #d0d5e2; color:#1f2430; }
        #kpi { background:white; border:1px solid #dfe3ee; border-left:4px solid #3b5bdb; border-radius:8px; }
        #kpi QLabel { background:transparent; }
        QHeaderView::section { background:#e9ecf5; padding:4px; border:1px solid #d0d5e2; color:#1f2430; }
        QGroupBox { border:1px solid #d0d5e2; border-radius:6px; margin-top:10px; padding-top:8px; }
        QGroupBox::title { subcontrol-origin: margin; left:10px; padding:0 4px; }
    )";
    const QString darkSs = R"(
        QMainWindow, QWidget { background:#161a22; color:#e1e4eb; font-size:10pt; }
        #side, #logo { background:#0f121a; }
        QToolBar { background:#1e2128; border-bottom:1px solid #343a48; spacing:6px; padding:3px; }
        QToolButton { padding:5px 10px; border-radius:5px; background:transparent; color:#e1e4eb; }
        QToolButton:hover { background:#262b36; }
        QProgressBar { border:none; background:#343a48; height:8px; border-radius:4px; }
        QProgressBar::chunk { background:#3b5bdb; border-radius:4px; }
        #nav { background:#0f121a; color:#aeb6c8; border:none; outline:0; font-size:11pt; }
        #nav::item { padding:13px 14px; } #nav::item:selected { background:#3b5bdb; color:white; }
        QPushButton { background:#3b5bdb; color:white; border:none; border-radius:5px; padding:6px 12px; }
        QPushButton:hover { background:#4c6ef5; }
        QTableView, QTableWidget, QTextBrowser, QTextEdit, QLineEdit, QComboBox, QSpinBox, QListWidget { background:#1e2128; border:1px solid #343a48; color:#e1e4eb; }
        #kpi { background:#1e2128; border:1px solid #343a48; border-left:4px solid #3b5bdb; border-radius:8px; }
        #kpi QLabel { background:transparent; }
        QHeaderView::section { background:#262b36; padding:4px; border:1px solid #343a48; color:#e1e4eb; }
        QGroupBox { border:1px solid #343a48; border-radius:6px; margin-top:10px; padding-top:8px; }
        QGroupBox::title { subcontrol-origin: margin; left:10px; padding:0 4px; }
    )";
    static const QMap<QString, QPair<QString, QString>> accents = {
        {"Blue", {"#3b5bdb", "#4c6ef5"}}, {"Green", {"#2f9e44", "#40c057"}}, {"Purple", {"#7048e8", "#845ef7"}},
        {"Orange", {"#e8590c", "#f76707"}}, {"Teal", {"#0c8599", "#15aabf"}}};
    const auto ac = accents.value(accentName, accents["Blue"]);
    QString ss = d ? darkSs : light;
    ss.replace("#3b5bdb", ac.first).replace("#4c6ef5", ac.second);
    qApp->setStyleSheet(ss);
    for (ChartWidget *c : allCharts) { c->setAccent(QColor(ac.first)); c->setDark(d); }
    QSettings().setValue("dark", d);
}

void MainWindow::setAccent(const QString &name)
{
    accentName = name;
    QSettings().setValue("accent", name);
    applyTheme(dark);
}

void MainWindow::setBusy(bool on, const QString &msg)
{
    busyCount = std::max(0, busyCount + (on ? 1 : -1));
    busyBar->setVisible(busyCount > 0);
    if (on) { statusBar()->showMessage(msg); QApplication::setOverrideCursor(Qt::BusyCursor); }
    else QApplication::restoreOverrideCursor();
}

void MainWindow::buildToolbar()
{
    QToolBar *tb = addToolBar("Main");
    tb->setObjectName("maintb");
    tb->setMovable(false);
    tb->addAction("📂 Open", this, [this] {
        importFiles(QFileDialog::getOpenFileNames(this, "Open data files", QString(), "Data (*.csv *.txt *.tsv *.json);;All files (*)"));
    });
    tb->addAction("🧪 Sample", this, [this] { openSample(); });
    tb->addSeparator();
    tb->addAction("↶ Undo", this, [this] { undo(); });
    tb->addAction("↷ Redo", this, [this] { redo(); });
    tb->addSeparator();
    tb->addAction("✨ Auto Analysis", this, [this] { runAutoAnalysis(); nav->setCurrentRow(6); });
    tb->addAction("📄 PDF Report", this, [this] { exportPdf(); });
    tb->addSeparator();
    tb->addAction("🌓 Theme", this, [this] { darkBox->setChecked(!dark); });
}

void MainWindow::refreshVisible()
{
    switch (pages->currentIndex()) {
    case 3: if (dirtyStats) updateStats(); break;
    case 4: if (dirtyViz) updateViz(); break;
    case 5: if (dirtyDash) updateDashboard(); break;
    default: break;
    }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *e)
{
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent *e)
{
    QStringList paths;
    for (const QUrl &u : e->mimeData()->urls()) if (u.isLocalFile()) paths << u.toLocalFile();
    if (paths.isEmpty()) return;
    importFiles(paths);
    nav->setCurrentRow(1);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    QSettings().setValue("geometry", saveGeometry());
    QMainWindow::closeEvent(e);
}

void MainWindow::buildMenus()
{
    QMenu *f = menuBar()->addMenu("&File");
    f->addAction("Open Data...", QKeySequence::Open, this, [this] {
        importFiles(QFileDialog::getOpenFileNames(this, "Open data files", QString(), "Data (*.csv *.txt *.tsv *.json);;All files (*)"));
    });
    f->addAction("Load Sample Dataset", this, [this] { openSample(); });
    f->addSeparator();
    f->addAction("Open Project (.minibi)...", this, [this] { openProject(); });
    f->addAction("Save Project...", QKeySequence::Save, this, [this] { saveProject(); });
    f->addAction("Export PDF Report", QKeySequence("Ctrl+E"), this, [this] { exportPdf(); });
    f->addSeparator();
    f->addAction("Exit", QKeySequence::Quit, this, &QWidget::close);
    QMenu *e = menuBar()->addMenu("&Edit");
    e->addAction("Undo", QKeySequence::Undo, this, [this] { undo(); });
    e->addAction("Redo", QKeySequence::Redo, this, [this] { redo(); });
    QMenu *vm = menuBar()->addMenu("&View");
    const QStringList pn = {"Home", "Data", "Transform", "Analysis", "Visualization", "Dashboard", "AI Insights", "Reports", "Database", "Settings"};
    for (int i = 0; i < pn.size(); ++i) {
        QAction *a = vm->addAction(pn[i]);
        a->setShortcut(QKeySequence(QString("Ctrl+%1").arg((i + 1) % 10)));
        connect(a, &QAction::triggered, this, [this, i] { nav->setCurrentRow(i); });
    }
    vm->addSeparator();
    vm->addAction("Refresh Dataset", QKeySequence(Qt::Key_F5), this, [this] { reloadDataset(curIdx); });
    QMenu *hm = menuBar()->addMenu("&Help");
    hm->addAction("About MiniBI", this, [this] {
        QMessageBox::about(this, "MiniBI", "<b>MiniBI v1.0 (V10)</b><br>Personal Business Intelligence & Data Analytics<br>C++17 · Qt 6 Widgets · CMake");
    });
}

// ---------------------------------------------------------------- dataset management
Dataset *MainWindow::cur()
{
    return (curIdx >= 0 && curIdx < int(datasets.size())) ? datasets[curIdx].get() : nullptr;
}

void MainWindow::addDataset(const DataTable &t, const QString &path)
{
    model->setTable(nullptr);
    auto d = std::make_unique<Dataset>();
    d->table = t;
    d->path = path;
    datasets.push_back(std::move(d));
    curIdx = int(datasets.size()) - 1;
    if (!path.isEmpty() && QFile::exists(path) && !watcher->files().contains(path)) watcher->addPath(path);
    applyDefaults();
    refreshAll();
}

void MainWindow::importFiles(const QStringList &paths)
{
    for (const QString &p : paths) importFile(p);
}

namespace {
struct ImportResult { bool ok = false; DataTable t; QString err, path; };
}

void MainWindow::importFile(const QString &path)
{
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == "csv" || ext == "txt" || ext == "tsv" || ext == "json") {
        setBusy(true, "Loading " + QFileInfo(path).fileName() + " ...");
        auto *w = new QFutureWatcher<ImportResult>(this);
        connect(w, &QFutureWatcher<ImportResult>::finished, this, [this, w] {
            ImportResult r = w->result();
            w->deleteLater();
            setBusy(false);
            if (!r.ok) { QMessageBox::warning(this, "Import failed", r.err); return; }
            addDataset(r.t, r.path);
            addRecent(r.path);
            statusBar()->showMessage(QString("Loaded %1 (%2 rows × %3 columns)").arg(r.t.name).arg(r.t.rowCount()).arg(r.t.colCount()), 6000);
            if (autoAnalyzeOnImport->isChecked()) runAutoAnalysis();
        });
        w->setFuture(QtConcurrent::run([path, ext] {          // UI freeze नहीं होता
            ImportResult r;
            r.path = path;
            r.ok = ext == "json" ? CsvIO::readJson(path, r.t, &r.err) : CsvIO::readDelimited(path, r.t, &r.err);
            return r;
        }));
        return;
    }
    if (ext == "db" || ext == "sqlite" || ext == "sqlite3") {
        dbPath->setText(path);
        nav->setCurrentRow(8);
        statusBar()->showMessage("SQLite file मिली - Database page में table चुनें");
    } else if (ext == "xlsx" || ext == "xls") {
        QMessageBox::information(this, "Excel Import", "XLSX/XLS import अभी उपलब्ध नहीं है.\nExcel में File → Save As → CSV UTF-8 करके import करें।");
    } else {
        QMessageBox::warning(this, "Import failed", "Unsupported file type: ." + ext);
    }
}

void MainWindow::reloadDataset(int idx)
{
    if (idx < 0 || idx >= int(datasets.size())) return;
    Dataset *d = datasets[idx].get();
    if (d->path.isEmpty()) { statusBar()->showMessage("इस dataset का source file नहीं है (sample/db)", 4000); return; }
    DataTable t; QString err; bool ok;
    const QString ext = QFileInfo(d->path).suffix().toLower();
    ok = ext == "json" ? CsvIO::readJson(d->path, t, &err) : CsvIO::readDelimited(d->path, t, &err);
    if (!ok) { statusBar()->showMessage("Refresh failed: " + err, 6000); return; }
    model->setTable(nullptr);
    d->table = t; d->undo.clear(); d->redo.clear();
    refreshAll();
    statusBar()->showMessage("Dataset refreshed: " + t.name, 4000);
}

void MainWindow::openSample()
{
    addDataset(makeSample(), QString());
    statusBar()->showMessage("Sample sales dataset loaded", 5000);
    if (autoAnalyzeOnImport->isChecked()) runAutoAnalysis();
}

void MainWindow::applyChange(const QString &what, const std::function<QString(DataTable &)> &fn)
{
    Dataset *d = cur();
    if (!d) { QMessageBox::information(this, "MiniBI", "पहले data import करें।"); return; }
    const DataTable backup = d->table;
    const QString msg = fn(d->table);
    d->undo.push_back(backup);
    if (d->undo.size() > 30) d->undo.removeFirst();
    d->redo.clear();
    refreshAll();
    statusBar()->showMessage(what + ": " + msg, 6000);
}

void MainWindow::undo()
{
    Dataset *d = cur();
    if (!d || d->undo.isEmpty()) return;
    d->redo.push_back(d->table);
    d->table = d->undo.takeLast();
    refreshAll();
    statusBar()->showMessage("Undo", 3000);
}

void MainWindow::redo()
{
    Dataset *d = cur();
    if (!d || d->redo.isEmpty()) return;
    d->undo.push_back(d->table);
    d->table = d->redo.takeLast();
    refreshAll();
    statusBar()->showMessage("Redo", 3000);
}

int MainWindow::pickColumn(const QString &title, bool allowAll)
{
    Dataset *d = cur();
    if (!d) { QMessageBox::information(this, "MiniBI", "पहले data import करें।"); return -2; }
    QStringList items;
    if (allowAll) items << "(All columns)";
    items << d->table.headers;
    bool ok = false;
    const QString s = QInputDialog::getItem(this, title, "Column:", items, 0, false, &ok);
    if (!ok) return -2;
    const int i = items.indexOf(s);
    return allowAll ? i - 1 : i;
}

void MainWindow::addRecent(const QString &path)
{
    QSettings s;
    QStringList r = s.value("recent").toStringList();
    r.removeAll(path);
    r.prepend(path);
    while (r.size() > 10) r.removeLast();
    s.setValue("recent", r);
    loadRecent();
}

void MainWindow::loadRecent()
{
    if (!recentList) return;
    recentList->clear();
    for (const QString &p : QSettings().value("recent").toStringList()) recentList->addItem(p);
}

void MainWindow::saveProject()
{
    if (datasets.empty()) { QMessageBox::information(this, "MiniBI", "Save करने के लिए कोई dataset नहीं है।"); return; }
    const QString path = QFileDialog::getSaveFileName(this, "Save project", "project.minibi", "MiniBI Project (*.minibi)");
    if (path.isEmpty()) return;
    QJsonArray arr;
    for (const auto &d : datasets) {
        QJsonObject o;
        o["name"] = d->table.name;
        o["path"] = d->path;
        o["headers"] = QJsonArray::fromStringList(d->table.headers);
        QJsonArray rows;
        for (const QStringList &r : d->table.rows) rows.append(QJsonArray::fromStringList(r));
        o["rows"] = rows;
        arr.append(o);
    }
    QJsonObject root{{"version", 1}, {"saved", QDateTime::currentDateTime().toString(Qt::ISODate)}, {"datasets", arr}};
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) { QMessageBox::warning(this, "Save failed", f.errorString()); return; }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    statusBar()->showMessage("Project saved: " + path, 5000);
}

void MainWindow::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this, "Open project", QString(), "MiniBI Project (*.minibi)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { QMessageBox::warning(this, "Open failed", f.errorString()); return; }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    const QJsonArray arr = doc.object().value("datasets").toArray();
    if (arr.isEmpty()) { QMessageBox::warning(this, "Open failed", "Project में datasets नहीं मिले।"); return; }
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        DataTable t;
        t.name = o["name"].toString();
        for (const QJsonValue &h : o["headers"].toArray()) t.headers << h.toString();
        for (const QJsonValue &r : o["rows"].toArray()) {
            QStringList row;
            for (const QJsonValue &c : r.toArray()) row << c.toString();
            t.rows.push_back(row);
        }
        addDataset(t, o["path"].toString());
    }
    statusBar()->showMessage("Project opened", 5000);
}

// ---------------------------------------------------------------- pages
QWidget *MainWindow::buildHome()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(28, 24, 28, 24);
    auto *title = new QLabel("<h1>MiniBI</h1><p>Personal Business Intelligence &amp; Data Analytics Platform</p>");
    v->addWidget(title);
    auto *row = new QHBoxLayout;
    row->addWidget(mkBtn("📂 Open Data File", this, [this] {
        importFiles(QFileDialog::getOpenFileNames(this, "Open data files", QString(), "Data (*.csv *.txt *.tsv *.json);;All files (*)"));
        if (!datasets.empty()) nav->setCurrentRow(1);
    }));
    row->addWidget(mkBtn("🧪 Load Sample Dataset", this, [this] { openSample(); nav->setCurrentRow(5); }));
    row->addWidget(mkBtn("📁 Open Project", this, [this] { openProject(); }));
    row->addStretch();
    v->addLayout(row);
    v->addWidget(new QLabel("<h3>Recent Files</h3>"));
    recentList = new QListWidget;
    connect(recentList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *it) {
        if (QFile::exists(it->text())) { importFile(it->text()); nav->setCurrentRow(1); }
        else QMessageBox::warning(this, "MiniBI", "File अब मौजूद नहीं है।");
    });
    v->addWidget(recentList, 1);
    return w;
}

QWidget *MainWindow::buildData()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel("Dataset:"));
    datasetCombo = new QComboBox;
    datasetCombo->setMinimumWidth(220);
    connect(datasetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        if (i < 0 || i >= int(datasets.size()) || i == curIdx) return;
        curIdx = i;
        applyDefaults();
        refreshAll();
    });
    row->addWidget(datasetCombo);
    row->addWidget(mkBtn("Import Files...", this, [this] {
        importFiles(QFileDialog::getOpenFileNames(this, "Open data files", QString(), "Data (*.csv *.txt *.tsv *.json);;All files (*)"));
    }));
    row->addWidget(mkBtn("↻ Refresh", this, [this] { reloadDataset(curIdx); }));
    row->addWidget(mkBtn("Remove Dataset", this, [this] {
        if (curIdx < 0) return;
        model->setTable(nullptr);
        datasets.erase(datasets.begin() + curIdx);
        curIdx = datasets.empty() ? -1 : 0;
        refreshAll();
    }));
    autoRefresh = new QCheckBox("Auto refresh when file changes");
    row->addWidget(autoRefresh);
    dataSearch = new QLineEdit;
    dataSearch->setPlaceholderText("🔎 Search in data...");
    dataSearch->setClearButtonEnabled(true);
    row->addWidget(dataSearch, 1);
    v->addLayout(row);
    dataInfo = new QLabel("No data loaded");
    v->addWidget(dataInfo);
    dataView = new QTableView;
    proxy = new QSortFilterProxyModel(this);
    proxy->setSourceModel(model);
    proxy->setFilterKeyColumn(-1);
    proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxy->setSortRole(Qt::UserRole);
    connect(dataSearch, &QLineEdit::textChanged, this, [this](const QString &t) { proxy->setFilterFixedString(t); });
    dataView->setModel(proxy);
    dataView->setSortingEnabled(true);
    dataView->setAlternatingRowColors(true);
    dataView->horizontalHeader()->setStretchLastSection(true);
    v->addWidget(dataView, 1);
    return w;
}

QWidget *MainWindow::buildTransform()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *box = new QGroupBox("Data Cleaning (Power Query style) - हर step पर Undo/Redo काम करता है");
    auto *g = new QGridLayout(box);
    int n = 0;
    auto add = [&](const QString &text, const std::function<void()> &fn) { g->addWidget(mkBtn(text, this, fn), n / 5, n % 5); ++n; };

    add("Remove Duplicates", [this] { applyChange("Remove duplicates", [](DataTable &t) { return QString("%1 rows removed").arg(Cleaning::removeDuplicates(t)); }); });
    add("Remove Empty Rows", [this] { applyChange("Remove empty rows", [](DataTable &t) { return QString("%1 rows removed").arg(Cleaning::removeEmptyRows(t)); }); });
    add("Remove Empty Columns", [this] { applyChange("Remove empty columns", [](DataTable &t) { return QString("%1 columns removed").arg(Cleaning::removeEmptyColumns(t)); }); });
    add("Trim Spaces", [this] { applyChange("Trim spaces", [](DataTable &t) { return QString("%1 cells fixed").arg(Cleaning::trimSpaces(t)); }); });
    add("Remove Special Chars", [this] {
        const int c = pickColumn("Remove special characters", true);
        if (c == -2) return;
        applyChange("Remove special chars", [c](DataTable &t) { return QString("%1 cells changed").arg(Cleaning::removeSpecialChars(t, c)); });
    });
    add("Find & Replace", [this] {
        const int c = pickColumn("Find & Replace", true);
        if (c == -2) return;
        bool ok;
        const QString f = QInputDialog::getText(this, "Find", "Find what:", QLineEdit::Normal, "", &ok);
        if (!ok) return;
        const QString r = QInputDialog::getText(this, "Replace", "Replace with:", QLineEdit::Normal, "", &ok);
        if (!ok) return;
        const bool contains = QMessageBox::question(this, "Match", "Cell के अंदर partial text भी replace करें?\n(No = पूरा cell match होने पर ही)") == QMessageBox::Yes;
        applyChange("Replace", [=](DataTable &t) { return QString("%1 cells changed").arg(Cleaning::replaceValues(t, c, f, r, contains)); });
    });
    add("Remove Null Rows", [this] {
        const int c = pickColumn("Remove rows with null in", true);
        if (c == -2) return;
        applyChange("Remove nulls", [c](DataTable &t) { return QString("%1 rows removed").arg(Cleaning::removeNullRows(t, c)); });
    });
    add("Handle Missing Values", [this] {
        const int c = pickColumn("Fill missing values in", true);
        if (c == -2) return;
        bool ok;
        const QString mode = QInputDialog::getItem(this, "Fill method", "Method:", {"Mean", "Median", "Mode", "Zero", "Previous", "Custom"}, 0, false, &ok);
        if (!ok) return;
        QString custom;
        if (mode == "Custom") { custom = QInputDialog::getText(this, "Custom value", "Value:", QLineEdit::Normal, "", &ok); if (!ok) return; }
        applyChange("Fill missing", [=](DataTable &t) { return QString("%1 cells filled").arg(Cleaning::fillMissing(t, c, mode, custom)); });
    });
    add("Change Data Type", [this] {
        const int c = pickColumn("Change data type", false);
        if (c < 0) return;
        bool ok;
        const QString ty = QInputDialog::getItem(this, "Type", "Convert to:", {"Number", "Date", "Text"}, 0, false, &ok);
        if (!ok) return;
        applyChange("Change type", [=](DataTable &t) { return QString("%1 cells converted").arg(Cleaning::convertType(t, c, ty)); });
    });
    add("Rename Column", [this] {
        const int c = pickColumn("Rename column", false);
        if (c < 0) return;
        bool ok;
        const QString nn = QInputDialog::getText(this, "Rename", "New name:", QLineEdit::Normal, cur()->table.headers[c], &ok);
        if (!ok || nn.trimmed().isEmpty()) return;
        applyChange("Rename", [=](DataTable &t) { Cleaning::renameColumn(t, c, nn); return QString("renamed"); });
    });
    add("Split Column", [this] {
        const int c = pickColumn("Split column", false);
        if (c < 0) return;
        bool ok;
        const QString d = QInputDialog::getText(this, "Delimiter", "Split by:", QLineEdit::Normal, " ", &ok);
        if (!ok || d.isEmpty()) return;
        applyChange("Split", [=](DataTable &t) { return Cleaning::splitColumn(t, c, d) ? QString("done") : QString("delimiter नहीं मिला"); });
    });
    add("Merge Columns", [this] {
        const int a = pickColumn("Merge - first column", false);
        if (a < 0) return;
        const int b = pickColumn("Merge - second column", false);
        if (b < 0) return;
        bool ok;
        const QString sep = QInputDialog::getText(this, "Separator", "Separator:", QLineEdit::Normal, " ", &ok);
        if (!ok) return;
        applyChange("Merge", [=](DataTable &t) { return Cleaning::mergeColumns(t, a, b, sep, QString()) ? QString("new column added") : QString("failed"); });
    });
    add("Sort", [this] {
        const int c = pickColumn("Sort by", false);
        if (c < 0) return;
        bool ok;
        const QString o = QInputDialog::getItem(this, "Order", "Order:", {"Ascending", "Descending"}, 0, false, &ok);
        if (!ok) return;
        applyChange("Sort", [=](DataTable &t) { Cleaning::sortBy(t, c, o == "Ascending"); return QString("sorted"); });
    });
    add("Filter Rows", [this] {
        const int c = pickColumn("Filter column", false);
        if (c < 0) return;
        bool ok;
        const QString op = QInputDialog::getItem(this, "Condition", "Keep rows where value is:", {"=", "!=", ">", "<", ">=", "<=", "contains"}, 0, false, &ok);
        if (!ok) return;
        const QString val = QInputDialog::getText(this, "Value", "Value:", QLineEdit::Normal, "", &ok);
        if (!ok) return;
        applyChange("Filter", [=](DataTable &t) { return QString("%1 rows removed").arg(Cleaning::filterRows(t, c, op, val)); });
    });
    add("Delete Column", [this] {
        const int c = pickColumn("Delete column", false);
        if (c < 0) return;
        applyChange("Delete column", [c](DataTable &t) { Cleaning::dropColumn(t, c); return QString("deleted"); });
    });
    add("↶ Undo", [this] { undo(); });
    add("↷ Redo", [this] { redo(); });

    v->addWidget(box);
    transformView = new QTableView;
    transformView->setModel(model);
    transformView->setAlternatingRowColors(true);
    v->addWidget(transformView, 1);
    return w;
}

QWidget *MainWindow::buildAnalysis()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->addWidget(new QLabel("<b>Descriptive Statistics</b> (numeric columns)"));
    statsTable = new QTableWidget;
    statsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    v->addWidget(statsTable, 2);

    auto *mid = new QHBoxLayout;
    auto *left = new QVBoxLayout;
    auto *lr = new QHBoxLayout;
    lr->addWidget(new QLabel("<b>Matrix:</b>"));
    matrixMode = new QComboBox;
    matrixMode->addItems({"Correlation (Heatmap)", "Covariance"});
    connect(matrixMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { updateStats(); });
    lr->addWidget(matrixMode);
    lr->addStretch();
    left->addLayout(lr);
    matrixTable = new QTableWidget;
    matrixTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    left->addWidget(matrixTable);
    mid->addLayout(left, 3);
    auto *right = new QVBoxLayout;
    auto *rr = new QHBoxLayout;
    rr->addWidget(new QLabel("<b>Frequency of:</b>"));
    freqCol = new QComboBox;
    connect(freqCol, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { updateStats(); });
    rr->addWidget(freqCol, 1);
    right->addLayout(rr);
    freqTable = new QTableWidget;
    freqTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    right->addWidget(freqTable);
    mid->addLayout(right, 2);
    v->addLayout(mid, 3);

    auto *adv = new QGroupBox("Advanced Analytics");
    auto *av = new QVBoxLayout(adv);
    auto *ctl = new QHBoxLayout;
    advY = new QComboBox; advX = new QComboBox; advGroup = new QComboBox;
    advN = new QSpinBox; advN->setRange(1, 24); advN->setValue(3);
    ctl->addWidget(new QLabel("Y / Measure:")); ctl->addWidget(advY);
    ctl->addWidget(new QLabel("X (numeric):")); ctl->addWidget(advX);
    ctl->addWidget(new QLabel("Group / Time:")); ctl->addWidget(advGroup);
    ctl->addWidget(new QLabel("N (periods / clusters):")); ctl->addWidget(advN);
    ctl->addStretch();
    av->addLayout(ctl);
    auto *btns = new QHBoxLayout;
    const char *names[] = {"Regression", "Forecast", "Outliers", "Growth %", "ABC Analysis", "Clustering", "Classify", "Moving Avg"};
    for (int i = 0; i < 8; ++i) btns->addWidget(mkBtn(names[i], this, [this, i] { runAdvanced(i); }));
    btns->addStretch();
    av->addLayout(btns);
    auto *res = new QHBoxLayout;
    advOut = new QTextBrowser;
    advChart = new ChartWidget;
    allCharts << advChart;
    res->addWidget(advOut, 2);
    res->addWidget(advChart, 3);
    av->addLayout(res);
    v->addWidget(adv, 4);
    return w;
}

QWidget *MainWindow::buildViz()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *row = new QHBoxLayout;
    vizType = new QComboBox; vizType->addItems(ChartWidget::typeNames());
    vizX = new QComboBox; vizY = new QComboBox;
    vizAgg = new QComboBox; vizAgg->addItems({"Sum", "Average", "Count", "Min", "Max"});
    row->addWidget(new QLabel("Chart:")); row->addWidget(vizType);
    row->addWidget(new QLabel("X / Category:")); row->addWidget(vizX, 1);
    row->addWidget(new QLabel("Y / Value:")); row->addWidget(vizY, 1);
    row->addWidget(new QLabel("Aggregate:")); row->addWidget(vizAgg);
    row->addWidget(mkBtn("✨ Smart Chart", this, [this] { smartChart(); }));
    row->addWidget(mkBtn("Export PNG", this, [this] { exportChartPng(vizChart); }));
    v->addLayout(row);
    for (QComboBox *cb : {vizType, vizX, vizY, vizAgg})
        connect(cb, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { updateViz(); });
    vizChart = new ChartWidget;
    allCharts << vizChart;
    v->addWidget(vizChart, 1);
    v->addWidget(new QLabel("Tip: Scatter में X और Y दोनों numeric चुनें. Histogram/Box Plot सिर्फ Y column इस्तेमाल करते हैं."));
    return w;
}

QWidget *MainWindow::buildDashboard()
{
    dashPage = new QWidget;
    auto *v = new QVBoxLayout(dashPage);
    auto *top = new QHBoxLayout;
    top->addWidget(new QLabel("<b>Global Slicer:</b>"));
    dashFilterCol = new QComboBox; dashFilterVal = new QComboBox;
    dashFilterCol->setMinimumWidth(150); dashFilterVal->setMinimumWidth(150);
    connect(dashFilterCol, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        Dataset *d = cur();
        QSignalBlocker b(dashFilterVal);
        dashFilterVal->clear();
        dashFilterVal->addItem("(All)");
        if (d && dashFilterCol->currentIndex() > 0) {
            const int c = d->table.headers.indexOf(dashFilterCol->currentText());
            QStringList vals;
            for (const QStringList &r : d->table.rows) if (c >= 0 && c < r.size() && !vals.contains(r[c])) vals << r[c];
            vals.sort();
            dashFilterVal->addItems(vals);
        }
        b.unblock();
        updateDashboard();
    });
    connect(dashFilterVal, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { updateDashboard(); });
    top->addWidget(dashFilterCol); top->addWidget(dashFilterVal);
    top->addStretch();
    top->addWidget(mkBtn("Export Dashboard PNG", this, [this] {
        const QString path = QFileDialog::getSaveFileName(this, "Export dashboard", "dashboard.png", "PNG (*.png)");
        if (!path.isEmpty()) dashPage->grab().save(path);
    }));
    v->addLayout(top);
    auto *kpiHost = new QWidget;
    kpiLay = new QHBoxLayout(kpiHost);
    kpiLay->setContentsMargins(0, 0, 0, 0);
    v->addWidget(kpiHost);
    auto *grid = new QGridLayout;
    for (int i = 0; i < 4; ++i) {
        dash[i] = new ChartWidget;
        allCharts << dash[i];
        grid->addWidget(dash[i], i / 2, i % 2);
    }
    v->addLayout(grid, 1);
    return dashPage;
}

QWidget *MainWindow::buildAi()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *row = new QHBoxLayout;
    aiQuery = new QLineEdit;
    aiQuery->setPlaceholderText("पूछें: Which month has maximum sales?  /  Total profit by region  /  Predict next sales  /  सबसे ज्यादा बिक्री किस महीने में?");
    connect(aiQuery, &QLineEdit::returnPressed, this, [this] { askAi(); });
    row->addWidget(aiQuery, 1);
    row->addWidget(mkBtn("Ask", this, [this] { askAi(); }));
    row->addWidget(mkBtn("🔍 Auto Analysis", this, [this] { runAutoAnalysis(); }));
    v->addLayout(row);
    aiOut = new QTextBrowser;
    v->addWidget(aiOut, 3);
    aiChart = new ChartWidget;
    allCharts << aiChart;
    v->addWidget(aiChart, 2);
    return w;
}

QWidget *MainWindow::buildReports()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *row = new QHBoxLayout;
    reportTemplate = new QComboBox;
    reportTemplate->addItems({"Full Report", "Executive Summary", "Statistical Summary"});
    connect(reportTemplate, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) { reportPreview->setHtml(reportHtml(i)); });
    row->addWidget(new QLabel("Template:"));
    row->addWidget(reportTemplate);
    row->addWidget(mkBtn("📄 One-Click PDF Report", this, [this] { exportPdf(); }));
    row->addWidget(mkBtn("Export CSV (Excel-ready)", this, [this] { exportCsv(); }));
    row->addStretch();
    v->addLayout(row);
    reportPreview = new QTextBrowser;
    v->addWidget(reportPreview, 1);
    return w;
}

QWidget *MainWindow::buildDatabase()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    auto *row = new QHBoxLayout;
    dbPath = new QLineEdit;
    dbPath->setPlaceholderText("SQLite database file (.db / .sqlite)");
    row->addWidget(dbPath, 1);
    row->addWidget(mkBtn("Browse...", this, [this] {
        const QString p = QFileDialog::getSaveFileName(this, "SQLite file चुनें / नई बनाएँ", dbPath->text(), "SQLite (*.db *.sqlite *.sqlite3)", nullptr, QFileDialog::DontConfirmOverwrite);
        if (!p.isEmpty()) dbPath->setText(p);
    }));
    v->addLayout(row);
    auto *btns = new QHBoxLayout;
    btns->addWidget(mkBtn("List Tables", this, [this] {
        QString err;
        const QStringList t = listSqliteTables(dbPath->text(), &err);
        if (!err.isEmpty()) { QMessageBox::warning(this, "SQLite", err); return; }
        dbTables->clear();
        dbTables->addItems(t);
    }));
    btns->addWidget(mkBtn("Import Selected Table", this, [this] {
        if (!dbTables->currentItem()) { QMessageBox::information(this, "SQLite", "पहले list से table चुनें।"); return; }
        DataTable t; QString err;
        if (!loadSqliteTable(dbPath->text(), dbTables->currentItem()->text(), t, &err)) { QMessageBox::warning(this, "SQLite", err); return; }
        addDataset(t, QString());
        statusBar()->showMessage("Table imported from SQLite", 5000);
    }));
    btns->addWidget(mkBtn("Save Current Dataset → SQLite", this, [this] {
        if (!cur()) { QMessageBox::information(this, "SQLite", "कोई dataset नहीं है।"); return; }
        if (dbPath->text().isEmpty()) { QMessageBox::information(this, "SQLite", "पहले database file path भरें।"); return; }
        bool ok;
        const QString name = QInputDialog::getText(this, "Table name", "Table name:", QLineEdit::Normal, cur()->table.name, &ok);
        if (!ok || name.isEmpty()) return;
        QString err;
        if (!saveSqlite(dbPath->text(), name, &err)) QMessageBox::warning(this, "SQLite", err);
        else statusBar()->showMessage("Saved to SQLite", 5000);
    }));
    btns->addStretch();
    v->addLayout(btns);
    dbTables = new QListWidget;
    v->addWidget(dbTables, 1);
    v->addWidget(new QLabel("MySQL: roadmap V7 (Qt का QMYSQL driver अलग से build/deploy करना पड़ता है)."));
    return w;
}

QWidget *MainWindow::buildSettings()
{
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    darkBox = new QCheckBox("Dark mode");
    darkBox->setChecked(QSettings().value("dark", false).toBool());
    connect(darkBox, &QCheckBox::toggled, this, [this](bool on) { applyTheme(on); });
    autoAnalyzeOnImport = new QCheckBox("Dataset import करते ही Auto Analysis चलाएँ");
    autoAnalyzeOnImport->setChecked(true);
    v->addWidget(darkBox);
    auto *accRow = new QHBoxLayout;
    accRow->addWidget(new QLabel("Accent color:"));
    auto *accBox = new QComboBox;
    accBox->addItems({"Blue", "Green", "Purple", "Orange", "Teal"});
    accBox->setCurrentText(QSettings().value("accent", "Blue").toString());
    connect(accBox, &QComboBox::currentTextChanged, this, [this](const QString &n) { setAccent(n); });
    accRow->addWidget(accBox);
    accRow->addStretch();
    v->addLayout(accRow);
    v->addWidget(autoAnalyzeOnImport);
    v->addWidget(new QLabel("Shortcuts: Ctrl+1…0 = pages · Ctrl+O open · Ctrl+Z/Y undo/redo · Ctrl+E PDF · F5 refresh · Files को window पर drag & drop करें"));
    v->addStretch();
    return w;
}

// ---------------------------------------------------------------- refresh
void MainWindow::refreshAll()
{
    Dataset *d = cur();
    model->setTable(d ? &d->table : nullptr);
    {
        QSignalBlocker b(datasetCombo);
        datasetCombo->clear();
        for (const auto &ds : datasets) datasetCombo->addItem(ds->table.name.isEmpty() ? "dataset" : ds->table.name);
        datasetCombo->setCurrentIndex(curIdx);
    }
    QStringList heads, nums, dims;
    if (d) {
        heads = d->table.headers;
        for (int c = 0; c < d->table.colCount(); ++c) {
            if (d->table.columnType(c) == ColType::Number) nums << heads[c];
            if (d->table.columnType(c) != ColType::Number || d->table.uniqueCount(c) < 30) dims << heads[c];
        }
    }
    fillCombo(vizX, heads);
    fillCombo(vizY, heads);
    fillCombo(freqCol, heads);
    fillCombo(advY, nums);
    fillCombo(advX, nums);
    fillCombo(advGroup, QStringList("(row order)") + heads);
    {
        const QString keep = dashFilterCol->currentText();
        QSignalBlocker b(dashFilterCol);
        dashFilterCol->clear();
        dashFilterCol->addItem("(No filter)");
        if (d)
            for (int c = 0; c < d->table.colCount(); ++c)
                if (d->table.columnType(c) == ColType::Text && d->table.uniqueCount(c) <= 200) dashFilterCol->addItem(d->table.headers[c]);
        const int i = dashFilterCol->findText(keep);
        dashFilterCol->setCurrentIndex(i < 0 ? 0 : i);
    }
    if (d) {
        dataInfo->setText(QString("%1 - %2 rows × %3 columns   |   Undo steps: %4")
                              .arg(d->table.name).arg(d->table.rowCount()).arg(d->table.colCount()).arg(d->undo.size()));
        for (int c = 0; c < std::min(30, d->table.colCount()); ++c) { dataView->resizeColumnToContents(c); transformView->resizeColumnToContents(c); }
    } else dataInfo->setText("No data loaded");
    dirtyStats = dirtyViz = dirtyDash = true;
    refreshVisible();
    statusInfo->setText(d ? QString("%1  |  %2 rows × %3 cols").arg(d->table.name).arg(d->table.rowCount()).arg(d->table.colCount()) : QString("No dataset"));
}

void MainWindow::applyDefaults()
{
    Dataset *d = cur();
    if (!d) return;
    QSignalBlocker b1(vizX), b2(vizY), b3(vizType);
    fillCombo(vizX, d->table.headers);
    fillCombo(vizY, d->table.headers);
    const int dim = AiInsights::firstDimension(d->table);
    const int m = AiInsights::firstMeasure(d->table);
    if (dim >= 0) vizX->setCurrentIndex(dim);
    if (m >= 0) vizY->setCurrentIndex(m);
    vizType->setCurrentText(AiInsights::recommendChart(d->table, dim, m) == "Pie" ? "Bar" : AiInsights::recommendChart(d->table, dim, m));
}

void MainWindow::smartChart()
{
    Dataset *d = cur();
    if (!d) return;
    const int x = d->table.headers.indexOf(vizX->currentText()), y = d->table.headers.indexOf(vizY->currentText());
    const QString rec = AiInsights::recommendChart(d->table, x, y);
    vizType->setCurrentText(rec);
    statusBar()->showMessage("Smart Chart recommendation: " + rec, 5000);
}

void MainWindow::updateStats()
{
    dirtyStats = false;
    statsTable->clear(); matrixTable->clear(); freqTable->clear();
    statsTable->setRowCount(0); matrixTable->setRowCount(0); matrixTable->setColumnCount(0); freqTable->setRowCount(0);
    Dataset *d = cur();
    if (!d) return;
    const DataTable &t = d->table;
    QVector<int> nums;
    for (int c = 0; c < t.colCount() && nums.size() < 25; ++c) if (t.columnType(c) == ColType::Number) nums << c;   // max 25 columns
    QVector<QVector<double>> cache;
    for (int c : nums) cache << t.numericColumn(c);

    const QStringList cols = {"Count", "Sum", "Mean", "Median", "Mode", "Std Dev", "Variance", "Min", "Max", "Q1", "Q3", "P90"};
    statsTable->setColumnCount(cols.size());
    statsTable->setHorizontalHeaderLabels(cols);
    statsTable->setRowCount(nums.size());
    for (int i = 0; i < nums.size(); ++i) {
        const Stats::Summary s = Stats::summarize(cache[i]);
        const double vals[] = {double(s.count), s.sum, s.mean, s.median, s.mode, s.stddev, s.variance, s.min, s.max, s.q1, s.q3, s.p90};
        statsTable->setVerticalHeaderItem(i, new QTableWidgetItem(t.headers[nums[i]]));
        for (int j = 0; j < cols.size(); ++j) statsTable->setItem(i, j, new QTableWidgetItem(QString::number(vals[j], 'f', j == 0 ? 0 : 2)));
    }
    statsTable->resizeColumnsToContents();

    const bool corr = matrixMode->currentIndex() == 0;
    QStringList nh;
    for (int c : nums) nh << t.headers[c];
    matrixTable->setColumnCount(nums.size());
    matrixTable->setRowCount(nums.size());
    matrixTable->setHorizontalHeaderLabels(nh);
    matrixTable->setVerticalHeaderLabels(nh);
    for (int i = 0; i < nums.size(); ++i)
        for (int j = 0; j < nums.size(); ++j) {
            if (j < i) { matrixTable->setItem(i, j, new QTableWidgetItem(*matrixTable->item(j, i))); continue; }   // symmetric
            const double r = corr ? Stats::correlation(cache[i], cache[j]) : Stats::covariance(cache[i], cache[j]);
            auto *it = new QTableWidgetItem(QString::number(r, 'f', corr ? 2 : 1));
            if (corr) {
                QColor c = r >= 0 ? QColor(52, 120, 246) : QColor(235, 87, 87);
                c.setAlphaF(std::min(1.0, std::fabs(r)));
                it->setBackground(c);
                it->setForeground(std::fabs(r) > 0.5 ? QBrush(Qt::white) : QBrush(dark ? QColor(225, 228, 235) : QColor(30, 30, 30)));
            }
            matrixTable->setItem(i, j, it);
        }
    matrixTable->resizeColumnsToContents();

    const int fc = t.headers.indexOf(freqCol->currentText());
    if (fc >= 0) {
        const auto f = Stats::frequency(t.textColumn(fc));
        freqTable->setColumnCount(3);
        freqTable->setHorizontalHeaderLabels({"Value", "Count", "%"});
        const int n = std::min<int>(f.size(), 200);
        freqTable->setRowCount(n);
        for (int i = 0; i < n; ++i) {
            freqTable->setItem(i, 0, new QTableWidgetItem(f[i].first));
            freqTable->setItem(i, 1, new QTableWidgetItem(QString::number(f[i].second)));
            freqTable->setItem(i, 2, new QTableWidgetItem(QString::number(100.0 * f[i].second / std::max(1, t.rowCount()), 'f', 1)));
        }
        freqTable->resizeColumnsToContents();
    }
}

void MainWindow::updateViz()
{
    dirtyViz = false;
    Dataset *d = cur();
    if (!d || !vizChart) { if (vizChart) vizChart->clearData(); return; }
    const DataTable &t = d->table;
    const int x = t.headers.indexOf(vizX->currentText()), y = t.headers.indexOf(vizY->currentText());
    const ChartWidget::Type type = ChartWidget::typeFromName(vizType->currentText());
    vizChart->clearData();
    vizChart->setType(type);
    if (x < 0 || y < 0) return;
    if (type == ChartWidget::Scatter) {
        QVector<double> xs, ys;
        paired(t, x, y, xs, ys);
        if (xs.size() > 5000) { xs.resize(5000); ys.resize(5000); }
        vizChart->setTitle(QString("%1 vs %2").arg(t.headers[x], t.headers[y]));
        vizChart->setScatter(xs, ys, t.headers[x], t.headers[y]);
    } else if (type == ChartWidget::Histogram || type == ChartWidget::BoxPlot) {
        vizChart->setTitle(QString("%1 of %2").arg(type == ChartWidget::Histogram ? "Distribution" : "Box Plot", t.headers[y]));
        vizChart->setSamples(t.numericColumn(y));
    } else {
        QString agg = vizAgg->currentText();
        const bool yNum = t.columnType(y) == ColType::Number;
        if (!yNum) agg = "Count";
        const bool seq = type == ChartWidget::Line || type == ChartWidget::Area || type == ChartWidget::Waterfall;
        const Analytics::Grouped g = Analytics::aggregate(t, x, yNum ? y : -1, agg, !seq, seq ? 0 : 25);
        vizChart->setTitle(QString("%1 of %2 by %3").arg(agg, yNum ? t.headers[y] : QString("records"), t.headers[x]));
        vizChart->setCategorical(g.labels, g.values);
    }
}

DataTable MainWindow::dashboardTable() const
{
    const DataTable &src = datasets[curIdx]->table;
    if (!dashFilterCol || dashFilterCol->currentIndex() <= 0 || dashFilterVal->currentIndex() <= 0) return src;
    const int c = src.headers.indexOf(dashFilterCol->currentText());
    if (c < 0) return src;
    DataTable out = src;
    out.rows.clear();
    for (const QStringList &r : src.rows) if (c < r.size() && r[c] == dashFilterVal->currentText()) out.rows.push_back(r);
    return out;
}

void MainWindow::updateDashboard()
{
    dirtyDash = false;
    if (!kpiLay) return;
    while (QLayoutItem *it = kpiLay->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
    if (!cur()) { for (ChartWidget *c : dash) { c->clearData(); c->setTitle("Load data to see dashboard"); } return; }
    const DataTable t = dashboardTable();
    for (const auto &k : AiInsights::kpis(t)) {
        auto *card = new QFrame;
        card->setObjectName("kpi");
        auto *l = new QVBoxLayout(card);
        auto *a = new QLabel(k.first);
        auto *b = new QLabel("<span style='font-size:20pt;font-weight:600'>" + k.second + "</span>");
        l->addWidget(a); l->addWidget(b);
        kpiLay->addWidget(card);
    }
    kpiLay->addStretch();

    const int m = AiInsights::firstMeasure(t), dim = AiInsights::firstDimension(t);
    const int m2 = AiInsights::firstMeasure(t, m), dim2 = AiInsights::firstDimension(t, dim);
    for (ChartWidget *c : dash) c->clearData();
    if (m < 0) return;
    const bool money = DataTable::looksMoney(t.headers[m]);
    Q_UNUSED(money)
    if (dim >= 0) {
        const Analytics::Grouped g = Analytics::aggregate(t, dim, m, "Sum", true, 10);
        dash[0]->setType(g.chronological ? ChartWidget::Line : ChartWidget::Bar);
        dash[0]->setTitle(QString("%1 by %2").arg(t.headers[m], t.headers[dim]));
        dash[0]->setCategorical(g.labels, g.values);
        const int pc = (dim2 >= 0 && t.columnType(dim2) == ColType::Text) ? dim2 : dim;
        const Analytics::Grouped p = Analytics::aggregate(t, pc, m, "Sum", true, 6);
        dash[1]->setType(ChartWidget::Donut);
        dash[1]->setTitle(QString("%1 share by %2").arg(t.headers[m], t.headers[pc]));
        dash[1]->setCategorical(p.labels, p.values);
    }
    dash[2]->setType(ChartWidget::Histogram);
    dash[2]->setTitle("Distribution of " + t.headers[m]);
    dash[2]->setSamples(t.numericColumn(m));
    if (m2 >= 0 && dim >= 0) {
        const Analytics::Grouped g = Analytics::aggregate(t, dim, m2, "Sum", true, 10);
        dash[3]->setType(g.chronological ? ChartWidget::Area : ChartWidget::Bar);
        dash[3]->setTitle(QString("%1 by %2").arg(t.headers[m2], t.headers[dim]));
        dash[3]->setCategorical(g.labels, g.values);
    } else {
        dash[3]->setType(ChartWidget::BoxPlot);
        dash[3]->setTitle("Box Plot: " + t.headers[m]);
        dash[3]->setSamples(t.numericColumn(m));
    }
}

// ---------------------------------------------------------------- advanced analytics
void MainWindow::runAdvanced(int which)
{
    Dataset *d = cur();
    if (!d) { QMessageBox::information(this, "MiniBI", "पहले data import करें।"); return; }
    const DataTable &t = d->table;
    const int y = t.headers.indexOf(advY->currentText());
    const int x = t.headers.indexOf(advX->currentText());
    const int g = advGroup->currentIndex() - 1;                 // -1 = row order
    if (y < 0) { QMessageBox::information(this, "MiniBI", "Numeric column चाहिए।"); return; }
    const int n = advN->value();
    advChart->clearData();
    QString h;

    // series: group/time के हिसाब से sum, वरना row order
    auto series = [&](QStringList &labels) -> QVector<double> {
        if (g >= 0) { const auto gr = Analytics::aggregate(t, g, y, "Sum", false, 0); labels = gr.labels; return gr.values; }
        QVector<double> v = t.numericColumn(y);
        for (int i = 0; i < v.size(); ++i) labels << QString::number(i + 1);
        return v;
    };

    switch (which) {
    case 0: {   // regression
        QVector<double> xs, ys;
        paired(t, x, y, xs, ys);
        if (xs.size() < 3) { advOut->setHtml("<p>X और Y numeric columns चुनें (कम से कम 3 rows).</p>"); return; }
        const auto r = Analytics::linearRegression(xs, ys);
        const double c = Stats::correlation(xs, ys);
        h = QString("<h3>Linear Regression</h3><p><b>%1 = %2 + %3 × %4</b></p><ul><li>R² = %5</li><li>Correlation r = %6</li><li>Observations: %7</li></ul><p>%8</p>")
                .arg(t.headers[y], QString::number(r.intercept, 'f', 3), QString::number(r.slope, 'f', 4), t.headers[x])
                .arg(r.r2, 0, 'f', 3).arg(c, 0, 'f', 3).arg(xs.size())
                .arg(r.r2 >= 0.7 ? "Strong linear relationship." : (r.r2 >= 0.3 ? "Moderate relationship." : "Weak linear relationship."));
        advChart->setType(ChartWidget::Scatter);
        advChart->setTitle(QString("%1 vs %2 (R²=%3)").arg(t.headers[x], t.headers[y]).arg(r.r2, 0, 'f', 2));
        if (xs.size() > 5000) { xs.resize(5000); ys.resize(5000); }
        advChart->setScatter(xs, ys, t.headers[x], t.headers[y]);
        break;
    }
    case 1: {   // forecast
        QStringList labels;
        QVector<double> v = series(labels);
        if (v.size() < 3) { advOut->setHtml("<p>Forecast के लिए कम से कम 3 data points चाहिए.</p>"); return; }
        const QVector<double> fc = Analytics::forecast(v, n);
        const auto reg = Analytics::linearRegression([&] { QVector<double> i; for (int k = 0; k < v.size(); ++k) i << k; return i; }(), v);
        h = QString("<h3>Forecast: %1</h3><p>Method: linear trend (slope %2 per period, R² %3)</p><ul>").arg(t.headers[y]).arg(reg.slope, 0, 'f', 2).arg(reg.r2, 0, 'f', 2);
        for (int i = 0; i < fc.size(); ++i) h += QString("<li>Period +%1: <b>%2</b></li>").arg(i + 1).arg(Stats::fmtNum(fc[i], DataTable::looksMoney(t.headers[y])));
        h += "</ul>";
        QStringList l2 = labels;
        for (int i = 0; i < fc.size(); ++i) l2 << QString("F+%1").arg(i + 1);
        advChart->setType(ChartWidget::Line);
        advChart->setTitle("Actual + Forecast (dashed)");
        advChart->setCategorical(l2, v + fc);
        advChart->setForecastFrom(v.size());
        break;
    }
    case 2: {   // outliers
        const QVector<double> v = t.numericColumn(y);
        const auto idx = Analytics::outliersIQR(v);
        const double q1 = Stats::percentile(v, 25), q3 = Stats::percentile(v, 75), iqr = q3 - q1;
        h = QString("<h3>Outlier Detection (IQR rule)</h3><p>Normal range: %1 to %2</p><p><b>%3</b> outliers out of %4 values</p><ul>")
                .arg(Stats::fmtNum(q1 - 1.5 * iqr), Stats::fmtNum(q3 + 1.5 * iqr)).arg(idx.size()).arg(v.size());
        for (int i = 0; i < idx.size() && i < 30; ++i) h += QString("<li>value #%1: %2</li>").arg(idx[i] + 1).arg(v[idx[i]]);
        h += "</ul>";
        advChart->setType(ChartWidget::BoxPlot);
        advChart->setTitle("Box Plot: " + t.headers[y]);
        advChart->setSamples(v);
        break;
    }
    case 3: {   // growth
        QStringList labels;
        const QVector<double> v = series(labels);
        const QVector<double> gp = Analytics::growthPct(v);
        if (gp.isEmpty()) { advOut->setHtml("<p>Growth के लिए कम से कम 2 periods चाहिए.</p>"); return; }
        h = "<h3>Growth % (period-over-period)</h3><table border='1' cellpadding='3'><tr><th>Period</th><th>Value</th><th>Growth</th></tr>";
        for (int i = 1; i < v.size() && i < 60; ++i) h += QString("<tr><td>%1</td><td>%2</td><td>%3%</td></tr>").arg(labels[i]).arg(Stats::fmtNum(v[i])).arg(gp[i - 1], 0, 'f', 1);
        h += "</table>";
        const double total = v.first() == 0 ? 0 : (v.last() - v.first()) / std::fabs(v.first()) * 100.0;
        h += QString("<p>Overall (first → last): <b>%1%</b></p>").arg(total, 0, 'f', 1);
        advChart->setType(ChartWidget::Bar);
        advChart->setTitle("Growth %");
        advChart->setCategorical(labels.mid(1), gp);
        break;
    }
    case 4: {   // ABC
        if (g < 0) { advOut->setHtml("<p>ABC Analysis के लिए Group column (जैसे Product) चुनें.</p>"); return; }
        const auto gr = Analytics::aggregate(t, g, y, "Sum", true, 0);
        const auto items = Analytics::abcAnalysis(gr.labels, gr.values);
        h = "<h3>ABC Analysis</h3><p>A = पहले 80% value, B = अगले 15%, C = बाकी 5%</p><table border='1' cellpadding='3'><tr><th>Item</th><th>Value</th><th>Cum %</th><th>Class</th></tr>";
        QStringList l; QVector<double> vals;
        for (const auto &it : items) {
            h += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td><b>%4</b></td></tr>").arg(it.label.toHtmlEscaped(), Stats::fmtNum(it.value)).arg(it.cumPct, 0, 'f', 1).arg(it.cls);
            if (l.size() < 20) { l << it.label; vals << it.value; }
        }
        h += "</table>";
        advChart->setType(ChartWidget::Bar);
        advChart->setTitle("Pareto: " + t.headers[y] + " by " + t.headers[g]);
        advChart->setCategorical(l, vals);
        break;
    }
    case 5: {   // clustering
        QVector<double> xs, ys;
        paired(t, x, y, xs, ys);
        if (xs.size() < n) { advOut->setHtml("<p>X और Y numeric columns चुनें; N = clusters.</p>"); return; }
        const auto km = Analytics::kmeans(xs, ys, n);
        QVector<int> cnt(km.centers.size(), 0);
        for (int a : km.assign) ++cnt[a];
        h = QString("<h3>K-Means Clustering (k = %1)</h3><table border='1' cellpadding='3'><tr><th>Cluster</th><th>Size</th><th>Center (%2, %3)</th></tr>")
                .arg(km.centers.size()).arg(t.headers[x], t.headers[y]);
        for (int j = 0; j < km.centers.size(); ++j)
            h += QString("<tr><td>%1</td><td>%2</td><td>%3, %4</td></tr>").arg(j + 1).arg(cnt[j]).arg(km.centers[j].x(), 0, 'f', 2).arg(km.centers[j].y(), 0, 'f', 2);
        h += "</table>";
        advChart->setType(ChartWidget::Scatter);
        advChart->setTitle("Clustering data");
        if (xs.size() > 5000) { xs.resize(5000); ys.resize(5000); }
        advChart->setScatter(xs, ys, t.headers[x], t.headers[y]);
        break;
    }
    case 6: {   // classification (rule based segments)
        const QVector<double> v = t.numericColumn(y);
        if (v.size() < 4) return;
        const double q1 = Stats::percentile(v, 25), q3 = Stats::percentile(v, 75);
        const QString colName = t.headers[y] + "_Segment";
        applyChange("Classify", [=](DataTable &tb) {
            tb.headers << colName;
            for (QStringList &r : tb.rows) {
                double val;
                QString seg;
                if (y < r.size() && DataTable::parseNumber(r[y], val)) seg = val < q1 ? "Low" : (val > q3 ? "High" : "Medium");
                r << seg;
            }
            return QString("column '%1' added (Low < %2, High > %3)").arg(colName, Stats::fmtNum(q1), Stats::fmtNum(q3));
        });
        advOut->setHtml(QString("<h3>Classification</h3><p>नया column <b>%1</b> जुड़ गया: Low (&lt; Q1), Medium, High (&gt; Q3). Data page में देखें.</p>").arg(colName.toHtmlEscaped()));
        return;
    }
    case 7: {   // moving average / time series
        QStringList labels;
        const QVector<double> v = series(labels);
        if (v.size() < 3) return;
        const QVector<double> ma = Analytics::movingAverage(v, std::max(2, n));
        h = QString("<h3>Time Series - Moving Average (window %1)</h3><p>Latest value: %2 | Latest MA: %3</p>").arg(std::max(2, n)).arg(Stats::fmtNum(v.last())).arg(Stats::fmtNum(ma.last()));
        advChart->setType(ChartWidget::Line);
        advChart->setTitle("Moving Average of " + t.headers[y]);
        advChart->setCategorical(labels, ma);
        break;
    }
    }
    advOut->setHtml(h);
}

// ---------------------------------------------------------------- AI
void MainWindow::runAutoAnalysis()
{
    Dataset *d = cur();
    if (!d) return;
    aiOut->setHtml(AiInsights::autoAnalyze(d->table));
    const int dim = AiInsights::firstDimension(d->table), m = AiInsights::firstMeasure(d->table);
    aiChart->clearData();
    if (dim >= 0 && m >= 0) {
        const auto g = Analytics::aggregate(d->table, dim, m, "Sum", true, 12);
        aiChart->setType(g.chronological ? ChartWidget::Line : ChartWidget::Bar);
        aiChart->setTitle(QString("%1 by %2").arg(d->table.headers[m], d->table.headers[dim]));
        aiChart->setCategorical(g.labels, g.values);
    }
    statusBar()->showMessage("Auto Analysis तैयार है → AI Insights page", 6000);
}

void MainWindow::askAi()
{
    Dataset *d = cur();
    if (!d) { aiOut->setHtml("<p>पहले data import करें।</p>"); return; }
    const QString q = aiQuery->text().trimmed();
    if (q.isEmpty()) return;
    const AiInsights::Answer a = AiInsights::answer(d->table, q);
    aiOut->setHtml("<p><i>Q: " + q.toHtmlEscaped() + "</i></p>" + a.html);
    aiChart->clearData();
    if (a.values.isEmpty()) return;
    aiChart->setType(ChartWidget::typeFromName(a.chart));
    aiChart->setTitle(q);
    if (a.chart == "Histogram") aiChart->setSamples(a.values);
    else aiChart->setCategorical(a.labels, a.values);
    if (a.chart == "Line") {
        int f = -1;
        for (int i = 0; i < a.labels.size(); ++i) if (a.labels[i].startsWith("F+")) { f = i; break; }
        aiChart->setForecastFrom(f);
    }
}

// ---------------------------------------------------------------- reports / export
QString MainWindow::reportHtml(int templ) const
{
    if (curIdx < 0 || curIdx >= int(datasets.size())) return "<p>Report के लिए पहले data import करें।</p>";
    const DataTable &t = datasets[curIdx]->table;
    QString h = QString("<h1>MiniBI Report - %1</h1><p>Generated: %2</p>").arg(t.name.toHtmlEscaped(), QDateTime::currentDateTime().toString("dd MMM yyyy, hh:mm"));
    if (templ == 1) {
        h += "<h2>Key Metrics</h2><ul>";
        for (const auto &k : AiInsights::kpis(t)) h += QString("<li>%1: <b>%2</b></li>").arg(k.first.toHtmlEscaped(), k.second);
        h += "</ul>" + AiInsights::autoAnalyze(t);
        return h;
    }
    if (templ == 0) h += AiInsights::autoAnalyze(t);
    h += "<h2>Statistical Summary</h2><table border='1' cellspacing='0' cellpadding='4'><tr><th>Column</th><th>Count</th><th>Mean</th><th>Median</th><th>Std</th><th>Min</th><th>Max</th><th>Q1</th><th>Q3</th></tr>";
    for (int c = 0; c < t.colCount(); ++c) {
        if (t.columnType(c) != ColType::Number) continue;
        const Stats::Summary s = Stats::summarize(t.numericColumn(c));
        h += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6</td><td>%7</td><td>%8</td><td>%9</td></tr>")
                 .arg(t.headers[c].toHtmlEscaped()).arg(s.count).arg(s.mean, 0, 'f', 2).arg(s.median, 0, 'f', 2).arg(s.stddev, 0, 'f', 2)
                 .arg(s.min, 0, 'f', 2).arg(s.max, 0, 'f', 2).arg(s.q1, 0, 'f', 2).arg(s.q3, 0, 'f', 2);
    }
    h += "</table>";
    return h;
}

void MainWindow::exportPdf()
{
    Dataset *d = cur();
    if (!d) { QMessageBox::information(this, "MiniBI", "पहले data import करें।"); return; }
    const QString path = QFileDialog::getSaveFileName(this, "Export PDF report", d->table.name + "_report.pdf", "PDF (*.pdf)");
    if (path.isEmpty()) return;
    updateDashboard();
    QTextDocument doc;
    QString html = reportHtml(reportTemplate->currentIndex());
    if (reportTemplate->currentIndex() != 2) {
        html += "<h2>Dashboard Charts</h2>";
        for (int i = 0; i < 4; ++i) {
            const QString key = QString("chart%1").arg(i);
            doc.addResource(QTextDocument::ImageResource, QUrl(key), dash[i]->renderImage(QSize(900, 480)));
            html += QString("<p><img src='%1' width='600'></p>").arg(key);
        }
    }
    doc.setHtml(html);
    QPdfWriter pdf(path);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    pdf.setResolution(96);
    pdf.setTitle("MiniBI Report");
    doc.print(&pdf);
    statusBar()->showMessage("PDF saved: " + path, 6000);
}

void MainWindow::exportCsv()
{
    Dataset *d = cur();
    if (!d) { QMessageBox::information(this, "MiniBI", "पहले data import करें।"); return; }
    const QString path = QFileDialog::getSaveFileName(this, "Export CSV", d->table.name + ".csv", "CSV (*.csv)");
    if (path.isEmpty()) return;
    QString err;
    if (!CsvIO::writeCsv(d->table, path, &err, true)) QMessageBox::warning(this, "Export failed", err);
    else statusBar()->showMessage("CSV saved (Excel में सीधे खुलेगी): " + path, 6000);
}

void MainWindow::exportChartPng(ChartWidget *c)
{
    const QString path = QFileDialog::getSaveFileName(this, "Export chart", "chart.png", "PNG (*.png)");
    if (!path.isEmpty()) c->renderImage(QSize(1200, 700)).save(path);
}

// ---------------------------------------------------------------- SQLite
static QString qid(const QString &s) { QString t = s; t.remove('"'); return "\"" + t + "\""; }

bool MainWindow::saveSqlite(const QString &path, const QString &tableName, QString *err)
{
    const DataTable &t = cur()->table;
    const QString cn = "minibi_save";
    bool ok = true;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", cn);
        db.setDatabaseName(path);
        if (!db.open()) { *err = db.lastError().text(); ok = false; }
        else {
            QSqlQuery q(db);
            QStringList defs, ph;
            QVector<bool> isNum;
            for (int c = 0; c < t.colCount(); ++c) {
                const bool num = t.columnType(c) == ColType::Number;
                isNum << num;
                defs << qid(t.headers[c]) + (num ? " REAL" : " TEXT");
                ph << "?";
            }
            q.exec("DROP TABLE IF EXISTS " + qid(tableName));
            if (!q.exec("CREATE TABLE " + qid(tableName) + " (" + defs.join(", ") + ")")) { *err = q.lastError().text(); ok = false; }
            else {
                db.transaction();
                q.prepare("INSERT INTO " + qid(tableName) + " VALUES (" + ph.join(",") + ")");
                for (const QStringList &r : t.rows) {
                    for (int c = 0; c < t.colCount(); ++c) {
                        double v;
                        const QString s = c < r.size() ? r[c] : QString();
                        if (isNum[c]) q.addBindValue(DataTable::parseNumber(s, v) ? QVariant(v) : QVariant(QMetaType(QMetaType::Double)));
                        else q.addBindValue(s);
                    }
                    if (!q.exec()) { *err = q.lastError().text(); ok = false; break; }
                }
                ok ? db.commit() : db.rollback();
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(cn);
    return ok;
}

QStringList MainWindow::listSqliteTables(const QString &path, QString *err)
{
    QStringList out;
    const QString cn = "minibi_list";
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", cn);
        db.setDatabaseName(path);
        if (!QFile::exists(path) || !db.open()) *err = QFile::exists(path) ? db.lastError().text() : "File मौजूद नहीं है";
        else {
            QSqlQuery q(db);
            q.exec("SELECT name FROM sqlite_master WHERE type IN ('table','view') AND name NOT LIKE 'sqlite_%' ORDER BY name");
            while (q.next()) out << q.value(0).toString();
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(cn);
    return out;
}

bool MainWindow::loadSqliteTable(const QString &path, const QString &tableName, DataTable &out, QString *err)
{
    const QString cn = "minibi_load";
    bool ok = true;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", cn);
        db.setDatabaseName(path);
        if (!db.open()) { *err = db.lastError().text(); ok = false; }
        else {
            QSqlQuery q(db);
            if (!q.exec("SELECT * FROM " + qid(tableName))) { *err = q.lastError().text(); ok = false; }
            else {
                out = DataTable();
                out.name = tableName;
                const QSqlRecord rec = q.record();
                for (int i = 0; i < rec.count(); ++i) out.headers << rec.fieldName(i);
                while (q.next()) {
                    QStringList r;
                    for (int i = 0; i < rec.count(); ++i) r << (q.value(i).isNull() ? QString() : q.value(i).toString());
                    out.rows.push_back(r);
                }
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(cn);
    return ok;
}
