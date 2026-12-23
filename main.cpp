#include "database.h"
#include "logindialog.h"
#include "mainwindow.h"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("StudentAnalyzer");
    QCoreApplication::setApplicationName("StudentPerformanceAnalyzer");

    // The database lives in the per-user application data folder
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);

    Database db;
    QString error;
    if (!db.open(dir + "/students.db", &error)) {
        QMessageBox::critical(nullptr, QObject::tr("Database error"),
                              QObject::tr("Could not open the database:\n%1").arg(error));
        return 1;
    }

    LoginDialog login(&db);
    if (login.exec() != QDialog::Accepted)
        return 0;

    MainWindow w(&db, login.user());
    w.show();
    return a.exec();
}