// Tavrynexo ISO (Linux / Qt 6) - main window
#pragma once
#include <QAbstractTableModel>
#include <QHash>
#include <QIcon>
#include <QMainWindow>
#include <QStringList>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "iso_core.h"

class QAction;
class QActionGroup;
class QComboBox;
class QFileSystemModel;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QSplitter;
class QTableView;
class QTemporaryDir;
class QToolBar;
class QToolButton;
class QTreeView;
class QTreeWidget;
class QTreeWidgetItem;

// Coloured capacity bar (used / media capacity)
class CapacityBar : public QWidget {
    Q_OBJECT
public:
    explicit CapacityBar(QWidget* parent = nullptr);
    void setValues(quint64 used, quint64 capacity);
    QSize sizeHint() const override { return {240, 26}; }
    QSize minimumSizeHint() const override { return {120, 26}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    quint64 used_ = 0, cap_ = 0;
};

// Table model for the contents of one image folder
class ImageModel : public QAbstractTableModel {
    Q_OBJECT
public:
    struct Row {
        tvx::Node* node = nullptr;
        QString name;
        bool dir = false;
        quint64 size = 0;
        qint64 mtime = 0;
    };
    explicit ImageModel(QObject* parent = nullptr) : QAbstractTableModel(parent) {}
    void setDir(tvx::Node* dir);
    tvx::Node* nodeAt(int row) const { return row >= 0 && row < (int)rows_.size() ? rows_[row].node : nullptr; }
    int rowOf(const tvx::Node* n) const;
    void retranslate() {
        emit headerDataChanged(Qt::Horizontal, 0, 3);
        if (rowCount() > 0) emit dataChanged(index(0, 0), index(rowCount() - 1, 3));
    }

    int rowCount(const QModelIndex& = {}) const override { return (int)rows_.size(); }
    int columnCount(const QModelIndex& = {}) const override { return 4; }
    QVariant data(const QModelIndex& ix, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& ix) const override;
    bool setData(const QModelIndex& ix, const QVariant& v, int role) override;
    void sort(int column, Qt::SortOrder order) override;

    std::function<bool(tvx::Node*, const QString&)> renameFn;

private:
    std::vector<Row> rows_;
    int sortCol_ = 0;
    Qt::SortOrder sortOrder_ = Qt::AscendingOrder;
    void doSort();
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;
    void openImageFile(const QString& path);
    void setLanguage(int lang);

protected:
    void closeEvent(QCloseEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;

private:
    // construction
    void buildActions();
    void buildMenus();
    void buildToolbar();
    void buildUi();
    void retranslate();

    // state refresh
    void refreshAll();
    void rebuildTree();
    void addTreeNode(QTreeWidgetItem* parent, tvx::Node* n);
    void updateStatus();
    void updateTitle();
    void updatePathLabel();
    tvx::Node* resolvePath(const std::wstring& p) const;
    QList<tvx::Node*> selectedNodes() const;
    QStringList localSelection() const;

    // commands
    bool confirmDiscard();
    bool doSave(bool saveAs);
    void doNew();
    void doOpen();
    void reloadImage(const QString& path, const QString& keepCur, const QString* keepLabel);
    void addPaths(const QStringList& paths);
    void doAddFiles();
    void doAddFolder();
    void doAddButton();
    void doDelete();
    void doNewFolder();
    void doRename();
    void doExtract(bool all);
    void openFromImage(tvx::Node* n);
    void doSetBoot(bool efi);
    void doLoadBoot(bool efi);
    void doClearBoot();
    void doChecksum();
    void showProps();
    void navLocal(const QString& path);
    void localUp();
    void activateImage(const QModelIndex& ix);
    void activateLocal(const QModelIndex& ix);
    void imageContextMenu(const QPoint& pos);
    void localContextMenu(const QPoint& pos);
    bool runTask(int textId, std::function<bool(const tvx::ProgressFn&, std::wstring&)> fn, std::wstring& err);
    quint64 mediaBytes() const;
    QString isoFilter() const;

    tvx::Image img_;
    tvx::Node* cur_ = nullptr;
    std::map<const tvx::Node*, QTreeWidgetItem*> items_;
    bool busy_ = false;
    int tmpCounter_ = 0;
    std::unique_ptr<QTemporaryDir> tmp_;

    // widgets
    ImageModel* model_ = nullptr;
    QFileSystemModel* fsm_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QTableView* view_ = nullptr;
    QTreeView* local_ = nullptr;
    QLineEdit *edVol_ = nullptr, *edLoc_ = nullptr;
    QComboBox* media_ = nullptr;
    CapacityBar* cap_ = nullptr;
    QLabel *lblVol_ = nullptr, *lblMedia_ = nullptr, *lblTree_ = nullptr, *lblPath_ = nullptr, *lblLocal_ = nullptr;
    QLabel *stBoot_ = nullptr, *stImage_ = nullptr, *stLocal_ = nullptr;
    QPushButton* btnUp_ = nullptr;
    QSplitter* split_ = nullptr;
    QToolBar* toolbar_ = nullptr;
    QToolButton* bootButton_ = nullptr;
    QMenu *mFile_ = nullptr, *mActions_ = nullptr, *mBoot_ = nullptr, *mTools_ = nullptr, *mOptions_ = nullptr, *mLang_ = nullptr, *mHelp_ = nullptr;
    QActionGroup* langGroup_ = nullptr;
    QAction *aNew_, *aOpen_, *aSave_, *aSaveAs_, *aProps_, *aQuit_;
    QAction *aAddFiles_, *aAddFolder_, *aNewFolder_, *aDelete_, *aRename_, *aExtract_, *aExtractAll_, *aAdd_;
    QAction *aSetBios_, *aSetEfi_, *aLoadBios_, *aLoadEfi_, *aClearBoot_;
    QAction *aChecksum_, *aAbout_;
    QAction* aLang_[5] = {};
};
