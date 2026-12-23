#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

#include "database.h"

class QLabel;
class QProgressBar;
class QListWidget;
class QStackedWidget;
class QTableWidget;
class QTextBrowser;
class QGroupBox;
class BarChart;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(Database *db, const UserInfo &user, QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void addSemesterRow();
    void removeSemesterRow();
    void importCsv();
    void saveData();
    void reloadData();
    void logout();
    void analyze();
    void about();

private:
    void createMenus();
    void createPages();
    QWidget *makeDashboardPage();
    QWidget *makeSemesterPage();
    QWidget *makeSuggestionsPage();
    QWidget *makeSwotPage();
    QGroupBox *makeCard(const QString &title, QLabel *&valueLabel);
    QGroupBox *makeSwotBox(const QString &title, const QString &color, QTextBrowser *&browser);
    void updateSwot();
    void updateCharts();

    // Accounts and storage
    void startSession(const UserInfo &user);
    bool collectRecords(QList<RecordRow> &rows);
    bool saveToDatabase();
    void loadFromDatabase();
    bool maybeSave();
    void setDirty(bool dirty);
    void readSettings();
    void writeSettings();

    QListWidget *m_sidebar = nullptr;
    QStackedWidget *m_stack = nullptr;

    Database *m_db = nullptr;
    UserInfo m_user;
    bool m_dirty = false;
    QLabel *m_userLabel = nullptr;


    QLabel *m_overallLabel = nullptr;
    QLabel *m_cgpaLabel = nullptr;
    QLabel *m_subjectsLabel = nullptr;
    QLabel *m_weakestLabel = nullptr;
    BarChart *m_subjectChart = nullptr;
    BarChart *m_semesterChart = nullptr;


    QTableWidget *m_semesterTable = nullptr;


    QTextBrowser *m_suggestions = nullptr;


    QProgressBar *m_skillBars[6] = {};
    QLabel *m_skillNotes[6] = {};
    QTextBrowser *m_swotSummary = nullptr;
    QTextBrowser *m_strengths = nullptr;
    QTextBrowser *m_weaknesses = nullptr;
    QTextBrowser *m_opportunities = nullptr;
    QTextBrowser *m_threats = nullptr;
};

#endif // MAINWINDOW_H