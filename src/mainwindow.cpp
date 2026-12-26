// Tavrynexo ISO (Linux / Qt 6) - main window implementation
#include "mainwindow.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemModel>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLibraryInfo>
#include <QLineEdit>
#include <QLinearGradient>
#include <QLocale>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTableView>
#include <QTemporaryDir>
#include <QThread>
#include <QToolBar>
#include <QToolButton>
#include <QTranslator>
#include <QTreeView>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <atomic>
#include <thread>

// ======================================================================== localisation
namespace Str {
enum Id {
#define S(id, ...) id,
#include "strings.inc"
#undef S
    COUNT
};
}
static const wchar_t* const kStr[][5] = {
#define S(id, en, ar, fr, es, zh) {en, ar, fr, es, zh},
#include "strings.inc"
#undef S
};

static const char* const kLangCode[5] = {"en", "ar", "fr", "es", "zh_CN"};
static const char* const kLangName[5] = {"English", "العربية", "Français", "Español", "简体中文"};
static int g_lang = 0;

static QString Tx(int id) { return QString::fromWCharArray(kStr[id][g_lang]); }
static QString Tm(int id) { // text without the "\tShortcut" suffix kept in the shared string table
    QString s = Tx(id);
    int p = s.indexOf(QLatin1Char('\t'));
    return p >= 0 ? s.left(p) : s;
}
static QString Fmt(int id, const QString& a = QString(), const QString& b = QString()) {
    QString s = Tx(id);
    s.replace(QStringLiteral("{0}"), a);
    s.replace(QStringLiteral("{1}"), b);
    return s;
}
static QString W2Q(const std::wstring& w) { return QString::fromStdWString(w); }
static std::wstring Q2W(const QString& s) { return s.toStdWString(); }
static tvx::fs::path Q2P(const QString& s) { return tvx::fs::path(s.toUtf8().toStdString()); }

static const quint64 kMedia[] = {0, 737280000ull, 4700372992ull, 8543666176ull, 25025314816ull, 50050629632ull};
static const char* const kMediaName[] = {nullptr, "CD 700 MB", "DVD 4.7 GB", "DVD DL 8.5 GB", "Blu-ray 25 GB", "Blu-ray DL 50 GB"};

// Snap sets HOME to the snap's private folder; SNAP_REAL_HOME is the user's real home directory.
static QString startDir() {
    const QString real = qEnvironmentVariable("SNAP_REAL_HOME");
    return real.isEmpty() ? QDir::homePath() : real;
}

static QIcon iconForName(const QString& name, bool dir) {
    static QHash<QString, QIcon> cache;
    QString key = dir ? QStringLiteral("/dir") : QFileInfo(name).suffix().toLower();
    auto it = cache.find(key);
    if (it != cache.end()) return it.value();
    QIcon ic;
    if (dir) ic = QIcon::fromTheme(QStringLiteral("folder"), QApplication::style()->standardIcon(QStyle::SP_DirIcon));
    else {
        QMimeType mt = QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension);
        ic = QIcon::fromTheme(mt.iconName(), QIcon::fromTheme(mt.genericIconName(), QApplication::style()->standardIcon(QStyle::SP_FileIcon)));
    }
    cache.insert(key, ic);
    return ic;
}

// ======================================================================== CapacityBar
CapacityBar::CapacityBar(QWidget* parent) : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void CapacityBar::setValues(quint64 used, quint64 capacity) {
    used_ = used;
    cap_ = capacity;
    update();
}

void CapacityBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    p.setPen(QColor(150, 160, 185));
    p.setBrush(QColor(224, 229, 240));
    p.drawRoundedRect(r, 4, 4);
    double ratio = cap_ ? double(used_) / double(cap_) : 0.0;
    if (ratio > 0) {
        QRectF f = r;
        f.setWidth(r.width() * std::min(ratio, 1.0));
        if (layoutDirection() == Qt::RightToLeft) f.moveRight(r.right());
        QColor c = ratio > 1.0 ? QColor(214, 48, 49) : ratio > 0.9 ? QColor(240, 150, 20) : QColor(38, 170, 96);
        QLinearGradient g(f.topLeft(), f.bottomLeft());
        g.setColorAt(0, c.lighter(125));
        g.setColorAt(1, c);
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(f, 4, 4);
    }
    QLocale loc;
    QString t = loc.formattedDataSize(qint64(used_));
    if (cap_) t += QStringLiteral(" / ") + loc.formattedDataSize(qint64(cap_)) + QStringLiteral("  (%1%)").arg(int(ratio * 100.0 + 0.5));
    p.setPen(QColor(20, 28, 50));
    p.drawText(rect(), Qt::AlignCenter, t);
}

// ======================================================================== ImageModel
void ImageModel::setDir(tvx::Node* dir) {
    beginResetModel();
    rows_.clear();
    if (dir) {
        for (auto& k : dir->kids) {
            Row r;
            r.node = k.get();
            r.name = W2Q(k->name);
            r.dir = k->isDir;
            r.size = k->isDir ? 0 : k->size;
            r.mtime = k->mtime;
            rows_.push_back(std::move(r));
        }
    }
    doSort();
    endResetModel();
}

int ImageModel::rowOf(const tvx::Node* n) const {
    for (size_t i = 0; i < rows_.size(); i++)
        if (rows_[i].node == n) return (int)i;
    return -1;
}

QVariant ImageModel::data(const QModelIndex& ix, int role) const {
    if (!ix.isValid() || ix.row() >= (int)rows_.size()) return {};
    const Row& r = rows_[ix.row()];
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (ix.column()) {
            case 0: return r.name;
            case 1: return r.dir ? QString() : QLocale().formattedDataSize(qint64(r.size));
            case 2: {
                if (r.dir) return Tx(Str::TYPE_FOLDER);
                QString e = QFileInfo(r.name).suffix().toUpper();
                return (e.isEmpty() ? QString() : e + QLatin1Char(' ')) + Tx(Str::TYPE_FILE);
            }
            case 3: return QLocale().toString(QDateTime::fromSecsSinceEpoch(r.mtime), QLocale::ShortFormat);
        }
    } else if (role == Qt::DecorationRole && ix.column() == 0) {
        return iconForName(r.name, r.dir);
    } else if (role == Qt::TextAlignmentRole && ix.column() == 1) {
        return int(Qt::AlignRight | Qt::AlignVCenter);
    }
    return {};
}

QVariant ImageModel::headerData(int section, Qt::Orientation o, int role) const {
    if (o != Qt::Horizontal || role != Qt::DisplayRole) return {};
    static const int ids[4] = {Str::COL_NAME, Str::COL_SIZE, Str::COL_TYPE, Str::COL_DATE};
    return section >= 0 && section < 4 ? Tx(ids[section]) : QVariant();
}

Qt::ItemFlags ImageModel::flags(const QModelIndex& ix) const {
    Qt::ItemFlags f = QAbstractTableModel::flags(ix);
    if (ix.isValid() && ix.column() == 0) f |= Qt::ItemIsEditable;
    return f;
}

bool ImageModel::setData(const QModelIndex& ix, const QVariant& v, int role) {
    if (role != Qt::EditRole || !ix.isValid() || ix.column() != 0 || ix.row() >= (int)rows_.size()) return false;
    QString nn = v.toString().trimmed();
    if (!renameFn || !renameFn(rows_[ix.row()].node, nn)) return false;
    rows_[ix.row()].name = nn;
    emit dataChanged(ix, ix);
    return true;
}

void ImageModel::doSort() {
    std::stable_sort(rows_.begin(), rows_.end(), [this](const Row& a, const Row& b) {
        if (a.dir != b.dir) return a.dir;
        int c = 0;
        switch (sortCol_) {
            case 0: c = QString::localeAwareCompare(a.name, b.name); break;
            case 1: c = a.size < b.size ? -1 : (a.size > b.size ? 1 : 0); break;
            case 2: c = QString::localeAwareCompare(QFileInfo(a.name).suffix(), QFileInfo(b.name).suffix()); break;
            case 3: c = a.mtime < b.mtime ? -1 : (a.mtime > b.mtime ? 1 : 0); break;
        }
        if (c == 0 && sortCol_ != 0) c = QString::localeAwareCompare(a.name, b.name);
        return sortOrder_ == Qt::AscendingOrder ? c < 0 : c > 0;
    });
}

void ImageModel::sort(int column, Qt::SortOrder order) {
    sortCol_ = column;
    sortOrder_ = order;
    emit layoutAboutToBeChanged();
    doSort();
    emit layoutChanged();
}

// ======================================================================== MainWindow: construction
MainWindow::MainWindow() {
    QSettings st(QStringLiteral("Tavrynexo"), QStringLiteral("ISO"));
    int lang = st.value(QStringLiteral("language"), -1).toInt();
    if (lang < 0 || lang > 4) {
        switch (QLocale::system().language()) {
            case QLocale::Arabic: lang = 1; break;
            case QLocale::French: lang = 2; break;
            case QLocale::Spanish: lang = 3; break;
            case QLocale::Chinese: lang = 4; break;
            default: lang = 0;
        }
    }
    g_lang = lang;
    setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));
    setAcceptDrops(true);
    resize(1240, 760);
    buildActions();
    buildUi();
    buildMenus();
    buildToolbar();
    setLanguage(lang);
    refreshAll();
}

MainWindow::~MainWindow() = default;

void MainWindow::buildActions() {
    auto mk = [this](const char* icon) {
        auto* a = new QAction(this);
        if (icon) a->setIcon(QIcon(QStringLiteral(":/icons/%1.png").arg(QLatin1String(icon))));
        return a;
    };
    aNew_ = mk("new");           aNew_->setShortcut(QKeySequence::New);
    aOpen_ = mk("open");         aOpen_->setShortcut(QKeySequence::Open);
    aSave_ = mk("save");         aSave_->setShortcut(QKeySequence::Save);
    aSaveAs_ = mk(nullptr);      aSaveAs_->setShortcut(QKeySequence::SaveAs);
    aProps_ = mk("props");
    aQuit_ = mk(nullptr);        aQuit_->setShortcut(QKeySequence::Quit);
    aAddFiles_ = mk(nullptr);
    aAddFolder_ = mk(nullptr);
    aAdd_ = mk("add");
    aNewFolder_ = mk("newdir");
    aDelete_ = mk("delete");     aDelete_->setShortcut(QKeySequence::Delete);
    aRename_ = mk(nullptr);      aRename_->setShortcut(Qt::Key_F2);
    aExtract_ = mk("extract");
    aExtractAll_ = mk(nullptr);
    aSetBios_ = mk(nullptr);
    aSetEfi_ = mk(nullptr);
    aLoadBios_ = mk(nullptr);
    aLoadEfi_ = mk(nullptr);
    aClearBoot_ = mk(nullptr);
    aChecksum_ = mk("hash");
    aAbout_ = mk(nullptr);

    connect(aNew_, &QAction::triggered, this, [this] { doNew(); });
    connect(aOpen_, &QAction::triggered, this, [this] { doOpen(); });
    connect(aSave_, &QAction::triggered, this, [this] { doSave(false); });
    connect(aSaveAs_, &QAction::triggered, this, [this] { doSave(true); });
    connect(aProps_, &QAction::triggered, this, [this] { showProps(); });
    connect(aQuit_, &QAction::triggered, this, [this] { close(); });
    connect(aAddFiles_, &QAction::triggered, this, [this] { doAddFiles(); });
    connect(aAddFolder_, &QAction::triggered, this, [this] { doAddFolder(); });
    connect(aAdd_, &QAction::triggered, this, [this] { doAddButton(); });
    connect(aNewFolder_, &QAction::triggered, this, [this] { doNewFolder(); });
    connect(aDelete_, &QAction::triggered, this, [this] { doDelete(); });
    connect(aRename_, &QAction::triggered, this, [this] { doRename(); });
    connect(aExtract_, &QAction::triggered, this, [this] { doExtract(false); });
    connect(aExtractAll_, &QAction::triggered, this, [this] { doExtract(true); });
    connect(aSetBios_, &QAction::triggered, this, [this] { doSetBoot(false); });
    connect(aSetEfi_, &QAction::triggered, this, [this] { doSetBoot(true); });
    connect(aLoadBios_, &QAction::triggered, this, [this] { doLoadBoot(false); });
    connect(aLoadEfi_, &QAction::triggered, this, [this] { doLoadBoot(true); });
    connect(aClearBoot_, &QAction::triggered, this, [this] { doClearBoot(); });
    connect(aChecksum_, &QAction::triggered, this, [this] { doChecksum(); });
    connect(aAbout_, &QAction::triggered, this, [this] { QMessageBox::about(this, Tm(Str::I_ABOUT), Tx(Str::G_ABOUT)); });

    langGroup_ = new QActionGroup(this);
    for (int i = 0; i < 5; i++) {
        aLang_[i] = new QAction(QString::fromUtf8(kLangName[i]), this);
        aLang_[i]->setCheckable(true);
        langGroup_->addAction(aLang_[i]);
        connect(aLang_[i], &QAction::triggered, this, [this, i] { setLanguage(i); });
    }
}

void MainWindow::buildMenus() {
    mFile_ = menuBar()->addMenu(QString());
    mFile_->addAction(aNew_);
    mFile_->addAction(aOpen_);
    mFile_->addSeparator();
    mFile_->addAction(aSave_);
    mFile_->addAction(aSaveAs_);
    mFile_->addSeparator();
    mFile_->addAction(aProps_);
    mFile_->addSeparator();
    mFile_->addAction(aQuit_);

    mActions_ = menuBar()->addMenu(QString());
    mActions_->addAction(aAddFiles_);
    mActions_->addAction(aAddFolder_);
    mActions_->addAction(aNewFolder_);
    mActions_->addSeparator();
    mActions_->addAction(aRename_);
    mActions_->addAction(aDelete_);
    mActions_->addSeparator();
    mActions_->addAction(aExtract_);
    mActions_->addAction(aExtractAll_);

    mBoot_ = menuBar()->addMenu(QString());
    mBoot_->addAction(aSetBios_);
    mBoot_->addAction(aSetEfi_);
    mBoot_->addSeparator();
    mBoot_->addAction(aLoadBios_);
    mBoot_->addAction(aLoadEfi_);
    mBoot_->addSeparator();
    mBoot_->addAction(aClearBoot_);
    mBoot_->addAction(aProps_);

    mTools_ = menuBar()->addMenu(QString());
    mTools_->addAction(aChecksum_);

    mOptions_ = menuBar()->addMenu(QString());
    mLang_ = mOptions_->addMenu(QString());
    for (int i = 0; i < 5; i++) mLang_->addAction(aLang_[i]);

    mHelp_ = menuBar()->addMenu(QString());
    mHelp_->addAction(aAbout_);
}

void MainWindow::buildToolbar() {
    toolbar_ = addToolBar(QStringLiteral("main"));
    toolbar_->setMovable(false);
    toolbar_->setIconSize(QSize(40, 40));
    toolbar_->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    toolbar_->addAction(aNew_);
    toolbar_->addAction(aOpen_);
    toolbar_->addAction(aSave_);
    toolbar_->addSeparator();
    toolbar_->addAction(aAdd_);
    toolbar_->addAction(aNewFolder_);
    toolbar_->addAction(aDelete_);
    toolbar_->addAction(aExtract_);
    toolbar_->addSeparator();
    bootButton_ = new QToolButton;
    bootButton_->setIcon(QIcon(QStringLiteral(":/icons/boot.png")));
    bootButton_->setIconSize(QSize(40, 40));
    bootButton_->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
    bootButton_->setPopupMode(QToolButton::InstantPopup);
    bootButton_->setMenu(mBoot_);
    toolbar_->addWidget(bootButton_);
    toolbar_->addAction(aChecksum_);
    toolbar_->addAction(aProps_);
}

void MainWindow::buildUi() {
    auto* central = new QWidget;
    auto* vl = new QVBoxLayout(central);
    vl->setContentsMargins(6, 6, 6, 2);

    // info strip
    auto* strip = new QHBoxLayout;
    lblVol_ = new QLabel;
    edVol_ = new QLineEdit;
    edVol_->setMaxLength(16);
    edVol_->setMaximumWidth(220);
    lblMedia_ = new QLabel;
    media_ = new QComboBox;
    media_->addItem(QString());
    for (int i = 1; i < 6; i++) media_->addItem(QString::fromLatin1(kMediaName[i]));
    media_->setCurrentIndex(2);
    cap_ = new CapacityBar;
    strip->addWidget(lblVol_);
    strip->addWidget(edVol_);
    strip->addSpacing(12);
    strip->addWidget(lblMedia_);
    strip->addWidget(media_);
    strip->addSpacing(12);
    strip->addWidget(cap_, 1);
    vl->addLayout(strip);

    QFont bold = font();
    bold.setBold(true);

    // left: folder tree
    auto* leftBox = new QWidget;
    auto* lv = new QVBoxLayout(leftBox);
    lv->setContentsMargins(0, 0, 0, 0);
    lblTree_ = new QLabel;
    lblTree_->setFont(bold);
    tree_ = new QTreeWidget;
    tree_->setHeaderHidden(true);
    tree_->setAcceptDrops(false);
    lv->addWidget(lblTree_);
    lv->addWidget(tree_, 1);

    // middle: image contents
    auto* midBox = new QWidget;
    auto* mv = new QVBoxLayout(midBox);
    mv->setContentsMargins(0, 0, 0, 0);
    lblPath_ = new QLabel;
    lblPath_->setFont(bold);
    model_ = new ImageModel(this);
    model_->renameFn = [this](tvx::Node* n, const QString& nn) {
        std::wstring err;
        if (!n || !img_.rename(n, Q2W(nn), err)) {
            QMessageBox::warning(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_BADNAME));
            return false;
        }
        updateStatus();
        updateTitle();
        return true;
    };
    view_ = new QTableView;
    view_->setModel(model_);
    view_->setSelectionBehavior(QAbstractItemView::SelectRows);
    view_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view_->setShowGrid(false);
    view_->setAlternatingRowColors(true);
    view_->setSortingEnabled(true);
    view_->verticalHeader()->hide();
    view_->horizontalHeader()->setStretchLastSection(true);
    view_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    view_->setColumnWidth(0, 280);
    view_->setColumnWidth(1, 90);
    view_->setColumnWidth(2, 110);
    view_->setContextMenuPolicy(Qt::CustomContextMenu);
    view_->setAcceptDrops(false);
    view_->sortByColumn(0, Qt::AscendingOrder);
    mv->addWidget(lblPath_);
    mv->addWidget(view_, 1);

    // right: local computer
    auto* rightBox = new QWidget;
    auto* rv = new QVBoxLayout(rightBox);
    rv->setContentsMargins(0, 0, 0, 0);
    auto* row = new QHBoxLayout;
    btnUp_ = new QPushButton(QStringLiteral("\u2191"));
    btnUp_->setFixedWidth(36);
    edLoc_ = new QLineEdit;
    row->addWidget(btnUp_);
    row->addWidget(edLoc_, 1);
    lblLocal_ = new QLabel;
    lblLocal_->setFont(bold);
    fsm_ = new QFileSystemModel(this);
    fsm_->setFilter(QDir::AllEntries | QDir::NoDotAndDotDot);
    local_ = new QTreeView;
    local_->setModel(fsm_);
    local_->setRootIsDecorated(false);
    local_->setSortingEnabled(true);
    local_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    local_->setUniformRowHeights(true);
    local_->setAcceptDrops(false);
    local_->setContextMenuPolicy(Qt::CustomContextMenu);
    local_->setColumnWidth(0, 220);
    local_->sortByColumn(0, Qt::AscendingOrder);
    rv->addWidget(lblLocal_);
    rv->addLayout(row);
    rv->addWidget(local_, 1);

    split_ = new QSplitter(Qt::Horizontal);
    split_->addWidget(leftBox);
    split_->addWidget(midBox);
    split_->addWidget(rightBox);
    split_->setSizes({230, 560, 380});
    split_->setStretchFactor(0, 0);
    split_->setStretchFactor(1, 1);
    split_->setStretchFactor(2, 1);
    vl->addWidget(split_, 1);
    setCentralWidget(central);

    stBoot_ = new QLabel;
    stImage_ = new QLabel;
    stLocal_ = new QLabel;
    statusBar()->addWidget(stBoot_, 1);
    statusBar()->addWidget(stImage_, 1);
    statusBar()->addWidget(stLocal_, 1);

    // signals
    connect(tree_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* it, QTreeWidgetItem*) {
        if (busy_ || !it) return;
        cur_ = reinterpret_cast<tvx::Node*>(it->data(0, Qt::UserRole).value<quintptr>());
        model_->setDir(cur_);
        updatePathLabel();
    });
    connect(view_, &QTableView::activated, this, [this](const QModelIndex& ix) { activateImage(ix); });
    connect(view_, &QWidget::customContextMenuRequested, this, [this](const QPoint& p) { imageContextMenu(p); });
    connect(local_, &QTreeView::activated, this, [this](const QModelIndex& ix) { activateLocal(ix); });
    connect(local_, &QWidget::customContextMenuRequested, this, [this](const QPoint& p) { localContextMenu(p); });
    connect(btnUp_, &QPushButton::clicked, this, [this] { localUp(); });
    connect(edLoc_, &QLineEdit::returnPressed, this, [this] {
        QString p = edLoc_->text().trimmed();
        if (QDir(p).exists()) navLocal(p);
        else QApplication::beep();
    });
    connect(fsm_, &QFileSystemModel::directoryLoaded, this, [this](const QString&) {
        stLocal_->setText(Fmt(Str::ST_LOCAL, QString::number(fsm_->rowCount(local_->rootIndex()))));
    });
    connect(edVol_, &QLineEdit::textEdited, this, [this](const QString& t) {
        img_.vol.label = Q2W(t);
        img_.dirty = true;
        auto it = items_.find(img_.root());
        if (it != items_.end()) it->second->setText(0, t.isEmpty() ? QStringLiteral("ISO") : t);
        updateTitle();
        updateStatus();
    });
    connect(media_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) { updateStatus(); });

    navLocal(startDir());
}

void MainWindow::setLanguage(int lang) {
    g_lang = std::clamp(lang, 0, 4);
    QSettings(QStringLiteral("Tavrynexo"), QStringLiteral("ISO")).setValue(QStringLiteral("language"), g_lang);
    static QTranslator qtTr;
    QApplication::removeTranslator(&qtTr);
    if (qtTr.load(QStringLiteral("qtbase_") + QLatin1String(kLangCode[g_lang]), QLibraryInfo::path(QLibraryInfo::TranslationsPath)))
        QApplication::installTranslator(&qtTr);
    QApplication::setLayoutDirection(g_lang == 1 ? Qt::RightToLeft : Qt::LeftToRight);
    retranslate();
}

void MainWindow::retranslate() {
    mFile_->setTitle(Tx(Str::M_FILE));
    mActions_->setTitle(Tx(Str::M_ACTIONS));
    mBoot_->setTitle(Tx(Str::M_BOOT));
    mTools_->setTitle(Tx(Str::M_TOOLS));
    mOptions_->setTitle(Tx(Str::M_OPTIONS));
    mLang_->setTitle(Tx(Str::M_LANG));
    mHelp_->setTitle(Tx(Str::M_HELP));

    auto set = [](QAction* a, int menuId, int shortId = -1) {
        a->setText(Tm(menuId));
        a->setToolTip(Tm(menuId));
        if (shortId >= 0) a->setIconText(Tx(shortId));
    };
    set(aNew_, Str::I_NEW, Str::T_NEW);
    set(aOpen_, Str::I_OPEN, Str::T_OPEN);
    set(aSave_, Str::I_SAVE, Str::T_SAVE);
    set(aSaveAs_, Str::I_SAVEAS);
    set(aProps_, Str::I_PROPS, Str::T_PROPS);
    set(aQuit_, Str::I_EXIT);
    set(aAddFiles_, Str::I_ADDFILES);
    set(aAddFolder_, Str::I_ADDFOLDER);
    set(aAdd_, Str::I_ADDFILES, Str::T_ADD);
    set(aNewFolder_, Str::I_NEWFOLDER, Str::T_NEWDIR);
    set(aDelete_, Str::I_DELETE, Str::T_DELETE);
    set(aRename_, Str::I_RENAME);
    set(aExtract_, Str::I_EXTRACT, Str::T_EXTRACT);
    set(aExtractAll_, Str::I_EXTRACTALL);
    set(aSetBios_, Str::I_SETBIOS);
    set(aSetEfi_, Str::I_SETEFI);
    set(aLoadBios_, Str::I_LOADBIOS);
    set(aLoadEfi_, Str::I_LOADEFI);
    set(aClearBoot_, Str::I_CLEARBOOT);
    set(aChecksum_, Str::I_CHECKSUM, Str::T_HASH);
    set(aAbout_, Str::I_ABOUT);
    bootButton_->setText(Tx(Str::T_BOOT));
    for (int i = 0; i < 5; i++) aLang_[i]->setChecked(i == g_lang);

    lblVol_->setText(Tx(Str::L_VOLUME));
    lblMedia_->setText(Tx(Str::L_MEDIA));
    media_->setItemText(0, Tx(Str::L_MEDIA_NONE));
    lblTree_->setText(Tx(Str::L_IMAGE));
    lblLocal_->setText(Tx(Str::L_LOCAL));
    model_->retranslate();
    updatePathLabel();
    updateStatus();
    updateTitle();
}

// ======================================================================== state refresh
void MainWindow::refreshAll() {
    rebuildTree();
    model_->setDir(cur_);
    updatePathLabel();
    edVol_->setText(W2Q(img_.vol.label));
    updateStatus();
    updateTitle();
}

void MainWindow::addTreeNode(QTreeWidgetItem* parent, tvx::Node* n) {
    std::vector<tvx::Node*> dirs;
    for (auto& k : n->kids)
        if (k->isDir) dirs.push_back(k.get());
    std::sort(dirs.begin(), dirs.end(), [](tvx::Node* a, tvx::Node* b) { return QString::localeAwareCompare(W2Q(a->name), W2Q(b->name)) < 0; });
    for (tvx::Node* d : dirs) {
        auto* it = new QTreeWidgetItem(parent);
        it->setText(0, W2Q(d->name));
        it->setIcon(0, iconForName(QString(), true));
        it->setData(0, Qt::UserRole, QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(d)));
        items_[d] = it;
        addTreeNode(it, d);
    }
}

void MainWindow::rebuildTree() {
    busy_ = true;
    tree_->clear();
    items_.clear();
    auto* root = new QTreeWidgetItem(tree_);
    root->setText(0, img_.vol.label.empty() ? QStringLiteral("ISO") : W2Q(img_.vol.label));
    root->setIcon(0, QIcon::fromTheme(QStringLiteral("media-optical"), style()->standardIcon(QStyle::SP_DriveCDIcon)));
    root->setData(0, Qt::UserRole, QVariant::fromValue<quintptr>(reinterpret_cast<quintptr>(img_.root())));
    items_[img_.root()] = root;
    addTreeNode(root, img_.root());
    root->setExpanded(true);
    if (!cur_ || !items_.count(cur_)) cur_ = img_.root();
    QTreeWidgetItem* sel = items_[cur_];
    tree_->setCurrentItem(sel);
    tree_->scrollToItem(sel);
    busy_ = false;
}

quint64 MainWindow::mediaBytes() const {
    int i = media_->currentIndex();
    return i >= 0 && i < 6 ? kMedia[i] : 0;
}

void MainWindow::updateStatus() {
    tvx::Stats s = img_.stats();
    QString boot;
    if (img_.bios.active() && img_.efi.active()) boot = QStringLiteral("BIOS + UEFI");
    else if (img_.bios.active()) boot = QStringLiteral("BIOS");
    else if (img_.efi.active()) boot = QStringLiteral("UEFI");
    else boot = Tx(Str::ST_NOBOOT);
    QString p0 = Fmt(Str::ST_BOOT, boot);
    if (img_.dirty) p0 += QStringLiteral("  *") + Tx(Str::ST_MODIFIED);
    stBoot_->setText(p0);
    stImage_->setText(Fmt(Str::ST_IMAGE, QString::number(s.files), QLocale().formattedDataSize(qint64(s.bytes))));
    stLocal_->setText(Fmt(Str::ST_LOCAL, QString::number(fsm_->rowCount(local_->rootIndex()))));
    cap_->setValues(s.bytes, mediaBytes());
}

void MainWindow::updateTitle() {
    QString n = img_.path.empty() ? Tx(Str::ST_UNTITLED) : QString::fromStdString(img_.path.filename().string());
    setWindowTitle(n + (img_.dirty ? QStringLiteral(" *") : QString()) + QStringLiteral(" - Tavrynexo ISO"));
}

void MainWindow::updatePathLabel() {
    lblPath_->setText(Tx(Str::L_PATH) + QLatin1Char(' ') + (cur_ ? W2Q(tvx::Image::pathOf(cur_)) : QStringLiteral("/")));
}

tvx::Node* MainWindow::resolvePath(const std::wstring& p) const {
    tvx::Node* n = const_cast<tvx::Image&>(img_).root();
    size_t i = 0;
    while (i < p.size()) {
        if (p[i] == L'/') { i++; continue; }
        size_t j = p.find(L'/', i);
        std::wstring part = p.substr(i, j == std::wstring::npos ? std::wstring::npos : j - i);
        tvx::Node* c = n->find(part, false);
        if (!c || !c->isDir) break;
        n = c;
        if (j == std::wstring::npos) break;
        i = j + 1;
    }
    return n;
}

QList<tvx::Node*> MainWindow::selectedNodes() const {
    QList<tvx::Node*> v;
    const QModelIndexList rows = view_->selectionModel()->selectedRows();
    for (const QModelIndex& ix : rows)
        if (tvx::Node* n = model_->nodeAt(ix.row())) v.append(n);
    return v;
}

QStringList MainWindow::localSelection() const {
    QStringList v;
    const QModelIndexList rows = local_->selectionModel()->selectedRows(0);
    for (const QModelIndex& ix : rows) v << fsm_->filePath(ix);
    return v;
}

// ======================================================================== background tasks
bool MainWindow::runTask(int textId, std::function<bool(const tvx::ProgressFn&, std::wstring&)> fn, std::wstring& err) {
    QProgressDialog dlg(Tx(textId), Tx(Str::D_CANCEL), 0, 1000, this);
    dlg.setWindowTitle(QStringLiteral("Tavrynexo ISO"));
    dlg.setWindowModality(Qt::WindowModal);
    dlg.setMinimumDuration(0);
    dlg.setAutoClose(false);
    dlg.setAutoReset(false);
    dlg.setValue(0);
    dlg.show();

    std::atomic<bool> cancel{false}, done{false};
    std::atomic<int> permille{0};
    connect(&dlg, &QProgressDialog::canceled, &dlg, [&cancel] { cancel = true; });
    bool ok = false;
    tvx::ProgressFn cb = [&](uint64_t d, uint64_t t) {
        permille = t ? int(d * 1000 / t) : 0;
        return !cancel.load();
    };
    std::thread th([&] {
        ok = fn(cb, err);
        done = true;
    });
    while (!done) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 40);
        dlg.setValue(permille.load());
        QThread::msleep(15);
    }
    th.join();
    dlg.close();
    return ok;
}

// ======================================================================== commands
QString MainWindow::isoFilter() const {
    QString f = Tx(Str::G_FILTERISO);
    f.replace(QLatin1Char(';'), QLatin1Char(' '));
    return f;
}

bool MainWindow::confirmDiscard() {
    if (!img_.dirty) return true;
    QMessageBox::StandardButton r = QMessageBox::question(
        this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_SAVEQ),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Save) return doSave(false);
    return true;
}

void MainWindow::reloadImage(const QString& path, const QString& keepCur, const QString* keepLabel) {
    std::wstring err;
    if (!img_.open(Q2P(path), err)) {
        QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_OPENFAIL, W2Q(err)));
        img_.clear();
        cur_ = nullptr;
    } else {
        if (keepLabel) img_.vol.label = Q2W(*keepLabel);
        cur_ = resolvePath(Q2W(keepCur));
        if (img_.bootWarning) QMessageBox::warning(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_BOOTWARN));
    }
    refreshAll();
}

void MainWindow::doNew() {
    if (!confirmDiscard()) return;
    img_.clear();
    cur_ = nullptr;
    refreshAll();
}

void MainWindow::openImageFile(const QString& path) {
    if (!confirmDiscard()) return;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    reloadImage(path, QStringLiteral("/"), nullptr);
    QApplication::restoreOverrideCursor();
}

void MainWindow::doOpen() {
    QString f = QFileDialog::getOpenFileName(this, Tm(Str::I_OPEN), QString(), isoFilter() + QStringLiteral(";;") + Tx(Str::G_FILTERALL));
    if (!f.isEmpty()) openImageFile(f);
}

bool MainWindow::doSave(bool saveAs) {
    QString dest;
    if (saveAs || img_.path.empty()) {
        QString def = (img_.vol.label.empty() ? QStringLiteral("image") : W2Q(img_.vol.label)) + QStringLiteral(".iso");
        dest = QFileDialog::getSaveFileName(this, Tm(Str::I_SAVEAS), def, isoFilter());
        if (dest.isEmpty()) return false;
        if (QFileInfo(dest).suffix().isEmpty()) dest += QStringLiteral(".iso");
    } else {
        dest = QString::fromStdString(img_.path.string());
    }
    quint64 cap = mediaBytes();
    if (cap && img_.stats().bytes > cap) {
        QString media = QString::fromLatin1(kMediaName[media_->currentIndex()]);
        if (QMessageBox::question(this, QStringLiteral("Tavrynexo ISO"), Fmt(Str::G_OVERCAP, media)) != QMessageBox::Yes) return false;
    }
    QString keepCur = cur_ ? W2Q(tvx::Image::pathOf(cur_)) : QStringLiteral("/");
    QString keepLabel = W2Q(img_.vol.label);
    std::wstring err;
    const tvx::fs::path target = Q2P(dest);
    bool ok = runTask(Str::P_SAVING, [&](const tvx::ProgressFn& cb, std::wstring& e) { return img_.save(target, e, cb); }, err);
    if (!ok) {
        if (err != L"Cancelled") QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_FAIL, W2Q(err)));
        return false;
    }
    reloadImage(dest, keepCur, &keepLabel);
    QMessageBox::information(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_SAVED));
    return true;
}

void MainWindow::addPaths(const QStringList& paths) {
    if (paths.isEmpty()) return;
    tvx::Node* target = cur_ ? cur_ : img_.root();
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QString firstErr;
    for (const QString& p : paths) {
        std::wstring e;
        if (!img_.addPath(target, Q2P(p), e) && firstErr.isEmpty()) firstErr = W2Q(e);
    }
    QApplication::restoreOverrideCursor();
    refreshAll();
    if (!firstErr.isEmpty()) QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_FAIL, firstErr));
}

void MainWindow::doAddFiles() { addPaths(QFileDialog::getOpenFileNames(this, Tm(Str::I_ADDFILES))); }

void MainWindow::doAddFolder() {
    QString d = QFileDialog::getExistingDirectory(this, Tm(Str::I_ADDFOLDER));
    if (!d.isEmpty()) addPaths({d});
}

void MainWindow::doAddButton() {
    QStringList sel = localSelection();
    if (!sel.isEmpty()) addPaths(sel);
    else doAddFiles();
}

void MainWindow::doDelete() {
    QList<tvx::Node*> nodes = selectedNodes();
    if (nodes.isEmpty()) return;
    if (QMessageBox::question(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_CONFIRMDEL)) != QMessageBox::Yes) return;
    for (tvx::Node* n : nodes) img_.remove(n);
    refreshAll();
}

void MainWindow::doNewFolder() {
    tvx::Node* parent = cur_ ? cur_ : img_.root();
    std::wstring base = Q2W(Tx(Str::G_NEWFOLDERNAME)), nm = base;
    for (int i = 2; parent->find(nm); i++) nm = base + L" (" + std::to_wstring(i) + L")";
    tvx::Node* d = img_.addDir(parent, nm);
    if (!d) return;
    refreshAll();
    int row = model_->rowOf(d);
    if (row >= 0) {
        QModelIndex ix = model_->index(row, 0);
        view_->setFocus();
        view_->setCurrentIndex(ix);
        view_->scrollTo(ix);
        view_->edit(ix);
    }
}

void MainWindow::doRename() {
    QModelIndex ix = view_->currentIndex();
    if (!ix.isValid()) return;
    view_->setFocus();
    view_->edit(model_->index(ix.row(), 0));
}

void MainWindow::doExtract(bool all) {
    QList<tvx::Node*> nodes;
    if (all) nodes.append(img_.root());
    else {
        nodes = selectedNodes();
        if (nodes.isEmpty() && cur_) nodes.append(cur_);
    }
    if (nodes.isEmpty()) return;
    QString dest = QFileDialog::getExistingDirectory(this, all ? Tm(Str::I_EXTRACTALL) : Tm(Str::I_EXTRACT));
    if (dest.isEmpty()) return;
    const tvx::fs::path destPath = Q2P(dest);
    uint64_t grand = 0;
    for (tvx::Node* n : nodes) grand += tvx::Image::subtreeBytes(n);
    std::wstring err;
    bool ok = runTask(Str::P_EXTRACT, [&](const tvx::ProgressFn& cb, std::wstring& e) {
        uint64_t base = 0;
        for (tvx::Node* n : nodes) {
            uint64_t sz = tvx::Image::subtreeBytes(n);
            if (!img_.extract(n, destPath, e, [&](uint64_t d, uint64_t) { return cb(base + d, grand); })) return false;
            base += sz;
        }
        return true;
    }, err);
    if (ok) QMessageBox::information(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_EXTRACTED));
    else if (err != L"Cancelled") QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_FAIL, W2Q(err)));
}

void MainWindow::openFromImage(tvx::Node* n) {
    if (!tmp_) tmp_ = std::make_unique<QTemporaryDir>();
    if (!tmp_->isValid()) return;
    QString dir = tmp_->path() + QLatin1Char('/') + QString::number(tmpCounter_++);
    const tvx::fs::path dirPath = Q2P(dir);
    std::wstring err;
    bool ok = runTask(Str::P_EXTRACT, [&](const tvx::ProgressFn& cb, std::wstring& e) { return img_.extract(n, dirPath, e, cb); }, err);
    if (!ok) {
        if (err != L"Cancelled") QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_FAIL, W2Q(err)));
        return;
    }
    const QStringList files = QDir(dir).entryList(QDir::Files);
    if (!files.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(dir + QLatin1Char('/') + files.first()));
}

static void guessBoot(tvx::BootEntry& be, const std::wstring& name, bool efi) {
    std::wstring n;
    for (wchar_t c : name) n += (c >= L'A' && c <= L'Z') ? wchar_t(c + 32) : c;
    be.loadSectors = efi ? 1 : (n.find(L"etfsboot") != std::wstring::npos ? 8 : 4);
    be.infoTable = !efi && (n == L"isolinux.bin" || n == L"eltorito.img");
}

void MainWindow::doSetBoot(bool efi) {
    QList<tvx::Node*> sel = selectedNodes();
    if (sel.size() != 1 || sel[0]->isDir) {
        QMessageBox::warning(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_NOSELFILE));
        return;
    }
    tvx::BootEntry& be = efi ? img_.efi : img_.bios;
    img_.setBoot(be, sel[0]);
    guessBoot(be, sel[0]->name, efi);
    updateStatus();
    updateTitle();
    QMessageBox::information(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_BOOTSET));
}

void MainWindow::doLoadBoot(bool efi) {
    QString f = QFileDialog::getOpenFileName(this, efi ? Tm(Str::I_LOADEFI) : Tm(Str::I_LOADBIOS));
    if (f.isEmpty()) return;
    tvx::BootEntry& be = efi ? img_.efi : img_.bios;
    std::wstring err;
    if (!img_.setBootFromDisk(be, Q2P(f), err)) {
        QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_FAIL, W2Q(err)));
        return;
    }
    guessBoot(be, be.node->name, efi);
    updateStatus();
    updateTitle();
    QMessageBox::information(this, QStringLiteral("Tavrynexo ISO"), Tx(Str::G_BOOTSET));
}

void MainWindow::doClearBoot() {
    img_.bios.reset();
    img_.efi.reset();
    img_.dirty = true;
    updateStatus();
    updateTitle();
}

void MainWindow::doChecksum() {
    QString file;
    QStringList sel = localSelection();
    if (sel.size() == 1 && QFileInfo(sel[0]).isFile()) file = sel[0];
    else if (!img_.path.empty()) file = QString::fromStdString(img_.path.string());
    else file = QFileDialog::getOpenFileName(this, Tm(Str::I_CHECKSUM));
    if (file.isEmpty()) return;

    QString result;
    std::wstring err;
    bool ok = runTask(Str::P_HASH, [&](const tvx::ProgressFn& cb, std::wstring& e) {
        QFile f(file);
        if (!f.open(QIODevice::ReadOnly)) { e = L"Cannot open the file"; return false; }
        QCryptographicHash md5(QCryptographicHash::Md5), sha1(QCryptographicHash::Sha1), sha256(QCryptographicHash::Sha256);
        const qint64 total = f.size();
        qint64 done = 0;
        while (!f.atEnd()) {
            QByteArray b = f.read(1 << 20);
            if (b.isEmpty()) break;
            md5.addData(b);
            sha1.addData(b);
            sha256.addData(b);
            done += b.size();
            if (!cb(uint64_t(done), uint64_t(total))) { e = L"Cancelled"; return false; }
        }
        result = Fmt(Str::G_HASHFILE, file) + QStringLiteral("\n\nMD5:\n") + QString::fromLatin1(md5.result().toHex()) +
                 QStringLiteral("\n\nSHA-1:\n") + QString::fromLatin1(sha1.result().toHex()) +
                 QStringLiteral("\n\nSHA-256:\n") + QString::fromLatin1(sha256.result().toHex());
        return true;
    }, err);
    if (!ok) {
        if (err != L"Cancelled") QMessageBox::critical(this, Tx(Str::G_ERROR), Fmt(Str::G_FAIL, W2Q(err)));
        return;
    }
    QDialog d(this);
    d.setWindowTitle(Tx(Str::G_CHECKSUMS));
    d.resize(640, 320);
    auto* lay = new QVBoxLayout(&d);
    auto* text = new QPlainTextEdit(result);
    text->setReadOnly(true);
    lay->addWidget(text);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok);
    bb->button(QDialogButtonBox::Ok)->setText(Tx(Str::D_OK));
    auto* copy = bb->addButton(Tx(Str::D_COPY), QDialogButtonBox::ActionRole);
    connect(copy, &QPushButton::clicked, &d, [result] { QApplication::clipboard()->setText(result); });
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    lay->addWidget(bb);
    d.exec();
}

void MainWindow::showProps() {
    QDialog d(this);
    d.setWindowTitle(Tx(Str::D_PROPS));
    auto* vl = new QVBoxLayout(&d);
    auto* form = new QFormLayout;
    auto* label = new QLineEdit(W2Q(img_.vol.label));
    label->setMaxLength(16);
    auto* pub = new QLineEdit(W2Q(img_.vol.publisher));
    auto* prep = new QLineEdit(W2Q(img_.vol.preparer));
    auto* app = new QLineEdit(W2Q(img_.vol.application));
    for (QLineEdit* e : {pub, prep, app}) e->setMaxLength(128);
    form->addRow(Tx(Str::D_LABEL), label);
    form->addRow(Tx(Str::D_PUBLISHER), pub);
    form->addRow(Tx(Str::D_PREPARER), prep);
    form->addRow(Tx(Str::D_APPID), app);
    vl->addLayout(form);
    auto* jol = new QCheckBox(Tx(Str::D_JOLIET));
    jol->setChecked(img_.joliet);
    vl->addWidget(jol);

    auto* gb = new QGroupBox(Tx(Str::D_BOOTGRP));
    auto* bf = new QFormLayout(gb);
    auto nameOf = [](const tvx::BootEntry& be) {
        if (!be.active()) return Tx(Str::D_NONE);
        return W2Q(be.owned ? be.node->name : tvx::Image::pathOf(be.node));
    };
    bf->addRow(Tx(Str::D_BIOSIMG), new QLabel(nameOf(img_.bios)));
    bf->addRow(Tx(Str::D_EFIIMG), new QLabel(nameOf(img_.efi)));
    auto* sect = new QSpinBox;
    sect->setRange(1, 65535);
    sect->setValue(img_.bios.loadSectors);
    sect->setEnabled(img_.bios.active());
    bf->addRow(Tx(Str::D_SECTORS), sect);
    auto* patch = new QCheckBox(Tx(Str::D_PATCH));
    patch->setChecked(img_.bios.infoTable);
    patch->setEnabled(img_.bios.active());
    bf->addRow(patch);
    vl->addWidget(gb);

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(Tx(Str::D_OK));
    bb->button(QDialogButtonBox::Cancel)->setText(Tx(Str::D_CANCEL));
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    vl->addWidget(bb);
    if (d.exec() != QDialog::Accepted) return;

    img_.vol.label = Q2W(label->text());
    img_.vol.publisher = Q2W(pub->text());
    img_.vol.preparer = Q2W(prep->text());
    img_.vol.application = Q2W(app->text());
    img_.joliet = jol->isChecked();
    if (img_.bios.active()) {
        img_.bios.loadSectors = uint16_t(sect->value());
        img_.bios.infoTable = patch->isChecked();
    }
    img_.dirty = true;
    refreshAll();
}

// ---- local pane
void MainWindow::navLocal(const QString& path) {
    QString p = QDir::cleanPath(path);
    local_->setRootIndex(fsm_->setRootPath(p));
    edLoc_->setText(p);
    stLocal_->setText(Fmt(Str::ST_LOCAL, QString::number(fsm_->rowCount(local_->rootIndex()))));
}

void MainWindow::localUp() {
    QDir d(edLoc_->text());
    if (d.cdUp()) navLocal(d.absolutePath());
}

void MainWindow::activateImage(const QModelIndex& ix) {
    tvx::Node* n = model_->nodeAt(ix.row());
    if (!n) return;
    if (n->isDir) {
        auto it = items_.find(n);
        if (it != items_.end()) tree_->setCurrentItem(it->second);
    } else {
        openFromImage(n);
    }
}

void MainWindow::activateLocal(const QModelIndex& ix) {
    QString p = fsm_->filePath(ix);
    QFileInfo fi(p);
    if (fi.isDir()) { navLocal(p); return; }
    const QString ext = fi.suffix().toLower();
    if (ext == QLatin1String("iso") || ext == QLatin1String("img")) openImageFile(p);
    else addPaths({p});
}

void MainWindow::imageContextMenu(const QPoint& pos) {
    QMenu m(this);
    QList<tvx::Node*> sel = selectedNodes();
    if (!sel.isEmpty()) {
        m.addAction(aExtract_);
        m.addAction(aRename_);
        m.addAction(aDelete_);
        m.addSeparator();
    }
    m.addAction(aNewFolder_);
    m.addAction(aAddFiles_);
    m.addAction(aAddFolder_);
    if (sel.size() == 1 && !sel[0]->isDir) {
        m.addSeparator();
        m.addAction(aSetBios_);
        m.addAction(aSetEfi_);
    }
    m.exec(view_->viewport()->mapToGlobal(pos));
}

void MainWindow::localContextMenu(const QPoint& pos) {
    if (localSelection().isEmpty()) return;
    QMenu m(this);
    QAction* add = m.addAction(Tx(Str::I_ADDSEL));
    QAction* open = m.addAction(Tx(Str::I_OPENITEM));
    QAction* r = m.exec(local_->viewport()->mapToGlobal(pos));
    if (r == add) addPaths(localSelection());
    else if (r == open) {
        const QStringList s = localSelection();
        if (!s.isEmpty()) QDesktopServices::openUrl(QUrl::fromLocalFile(s.first()));
    }
}

// ---- events
void MainWindow::closeEvent(QCloseEvent* e) {
    if (confirmDiscard()) e->accept();
    else e->ignore();
}

void MainWindow::dragEnterEvent(QDragEnterEvent* e) {
    if (e->mimeData()->hasUrls()) e->acceptProposedAction();
}

void MainWindow::dropEvent(QDropEvent* e) {
    QStringList paths;
    for (const QUrl& u : e->mimeData()->urls())
        if (u.isLocalFile()) paths << u.toLocalFile();
    addPaths(paths);
    e->acceptProposedAction();
}
