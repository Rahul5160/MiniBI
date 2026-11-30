# MiniBI v1.0 – Personal Business Intelligence & Data Analytics

C++17 · Qt 6 Widgets · CMake · MinGW (Python का उपयोग नहीं)

## Build (Windows, Qt 6.12.1 + MinGW 15.1.0)
Qt Creator में `CMakeLists.txt` खोलें, Kit = *Qt 6.12.1 MinGW 64-bit*, Build → Run.

कमांड लाइन से:
```
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/mingw_64 -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
Deploy: `windeployqt build/MiniBI.exe` (Qt Sql का SQLite driver `sqldrivers/` में अपने-आप आता है).

## V10 (v1.0) में नया: Professional UI & Optimization
- **Performance:** CSV/JSON import background thread में (UI freeze नहीं), lazy page refresh (सिर्फ़ खुला page update होता है), column-type cache, correlation matrix में cached columns + symmetric calculation
- **UI:** logo sidebar, toolbar, 5 accent colors + Dark/Light, accent-coloured KPI cards, busy indicator, status-bar info, window size याद रखना
- **Data grid:** live search, header click से sort (numbers सही क्रम में), numbers right-aligned, header में type badge (# / Aa / ◷)
- **Productivity:** drag & drop files, shortcuts (Ctrl+1…0 pages, Ctrl+E PDF, F5 refresh)

## सभी features (v0.3 से जारी)
| Section | Features |
|---|---|
| Data | CSV / TXT / TSV / JSON import, multiple datasets, auto-refresh (file watcher), SQLite import |
| Transform | Duplicates, empty rows/cols, trim, find & replace, null removal, missing-value fill (Mean/Median/Mode/Zero/Previous/Custom), type change, rename, split, merge, sort, filter, special chars, delete column, **Undo/Redo (30 steps)** |
| Analysis | Count, Sum, Mean, Median, Mode, Std, Variance, Min, Max, Q1, Q3, P90, Correlation heatmap, Covariance, Frequency |
| Advanced | Regression, Forecast, Outliers (IQR), Growth %, ABC, K-Means, Classification (Low/Med/High), Moving Average |
| Visualization | 11 charts: Bar, Line, Area, Pie, Donut, Scatter, Histogram, Box Plot, Waterfall, Funnel, Radar + Smart Chart + PNG export |
| Dashboard | Auto KPI cards, 4 auto charts, global slicer, PNG export |
| AI Insights | Auto Analysis, chart recommendation, natural-language query (English + थोड़ी Hindi), forecast, anomaly/correlation insights |
| Reports | One-click PDF (3 templates), Excel-ready CSV |
| Database | Save dataset → SQLite, list/import tables |
| Project | Save/Open `.minibi`, recent files, Dark/Light theme |

सवाल के उदाहरण: `Which month has maximum revenue?`, `total profit by region`, `predict next revenue`, `सबसे ज्यादा बिक्री किस महीने में?`

## Roadmap (अभी भी शामिल नहीं – V4–V9 के बचे हिस्से)
- XLSX/XLS import (V2) – अभी Excel से CSV में Save As करें
- Drag & drop dashboard builder, multiple pages, resize, save/load layout (V4)
- Heatmap/Stacked/Bubble/Combo chart types (V3 बाकी)
- MySQL (V7, QMYSQL driver चाहिए), Login/User accounts, Backup/Restore (V9)
- XLSX export, Print dashboard, custom report templates editor (V8)

## Code structure
`src/DataTable` (डेटा मॉडल + type detection) · `CsvIO` · `Stats` · `Cleaning` · `Analytics` · `AiInsights` · `ChartWidget` (QPainter charts) · `MainWindow` (UI)
