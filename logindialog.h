#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

// Header-only sign-in / create-account dialog (no Q_OBJECT, so nothing to add to the project).

#include "database.h"

#include <QDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTabWidget>
#include <QVBoxLayout>

class LoginDialog : public QDialog
{
public:
    explicit LoginDialog(Database *db, QWidget *parent = nullptr)
        : QDialog(parent), m_db(db)
    {
        setWindowTitle(tr("Student Performance Analyzer - Sign in"));
        setMinimumWidth(400);

        auto *heading = new QLabel(tr("Student Performance Analyzer"), this);
        heading->setAlignment(Qt::AlignCenter);
        heading->setStyleSheet("font-size: 18px; font-weight: bold; padding: 6px;");

        m_tabs = new QTabWidget(this);


        auto *loginPage = new QWidget;
        auto *loginForm = new QFormLayout(loginPage);
        m_loginUser = new QLineEdit;
        m_loginPass = new QLineEdit;
        m_loginPass->setEchoMode(QLineEdit::Password);
        m_loginBtn = new QPushButton(tr("Sign In"));
        loginForm->addRow(tr("Username"), m_loginUser);
        loginForm->addRow(tr("Password"), m_loginPass);
        loginForm->addRow(m_loginBtn);


        auto *regPage = new QWidget;
        auto *regForm = new QFormLayout(regPage);
        m_regName = new QLineEdit;
        m_regUser = new QLineEdit;
        m_regUser->setPlaceholderText(tr("3-32 letters, digits, . _ -"));
        m_regPass = new QLineEdit;
        m_regPass->setEchoMode(QLineEdit::Password);
        m_regPass->setPlaceholderText(tr("at least 6 characters"));
        m_regPass2 = new QLineEdit;
        m_regPass2->setEchoMode(QLineEdit::Password);
        m_regBtn = new QPushButton(tr("Create Account"));
        regForm->addRow(tr("Full name"), m_regName);
        regForm->addRow(tr("Username"), m_regUser);
        regForm->addRow(tr("Password"), m_regPass);
        regForm->addRow(tr("Confirm password"), m_regPass2);
        regForm->addRow(m_regBtn);

        m_tabs->addTab(loginPage, tr("Sign In"));
        m_tabs->addTab(regPage, tr("Create Account"));

        m_error = new QLabel(this);
        m_error->setWordWrap(true);
        m_error->setStyleSheet("color: #d9534f;");

        auto *layout = new QVBoxLayout(this);
        layout->addWidget(heading);
        layout->addWidget(m_tabs);
        layout->addWidget(m_error);


        QSettings s("StudentAnalyzer", "StudentPerformanceAnalyzer");
        m_loginUser->setText(s.value("lastUser").toString());
        (m_loginUser->text().isEmpty() ? m_loginUser : m_loginPass)->setFocus();
        m_loginBtn->setDefault(true);

        connect(m_loginBtn, &QPushButton::clicked, this, [this]() { doLogin(); });
        connect(m_regBtn, &QPushButton::clicked, this, [this]() { doRegister(); });
        connect(m_tabs, &QTabWidget::currentChanged, this, [this](int index) {
            m_error->clear();
            (index == 0 ? m_loginBtn : m_regBtn)->setDefault(true);   // Enter key triggers it
            (index == 0 ? m_loginUser : m_regName)->setFocus();
        });
    }


    UserInfo user() const { return m_user; }

private:
    void showError(const QString &message) { m_error->setText(message); }

    void finish(const UserInfo &user)
    {
        m_user = user;
        QSettings s("StudentAnalyzer", "StudentPerformanceAnalyzer");
        s.setValue("lastUser", user.username);
        accept();
    }

    void doLogin()
    {
        const QString username = m_loginUser->text().trimmed();
        if (username.isEmpty() || m_loginPass->text().isEmpty()) {
            showError(tr("Enter your username and password."));
            return;
        }
        UserInfo user;
        QString error;
        if (m_db->authenticate(username, m_loginPass->text(), &user, &error)) {
            finish(user);
        } else {
            showError(error);
            m_loginPass->clear();
            m_loginPass->setFocus();
        }
    }

    void doRegister()
    {
        const QString name = m_regName->text().trimmed();
        const QString username = m_regUser->text().trimmed();
        const QString password = m_regPass->text();

        static const QRegularExpression usernameRule(QStringLiteral("^[A-Za-z0-9_.-]{3,32}$"));

        if (name.isEmpty()) {
            showError(tr("Please enter your full name."));
            return;
        }
        if (!usernameRule.match(username).hasMatch()) {
            showError(tr("Username must be 3-32 characters: letters, digits, dot, underscore or dash."));
            return;
        }
        if (password.size() < 6) {
            showError(tr("Password must be at least 6 characters."));
            return;
        }
        if (password != m_regPass2->text()) {
            showError(tr("The two passwords do not match."));
            return;
        }

        UserInfo user;
        QString error;
        if (m_db->registerUser(username, name, password, &user, &error))
            finish(user);
        else
            showError(error);
    }

    Database *m_db;
    UserInfo m_user;

    QTabWidget *m_tabs = nullptr;
    QLabel *m_error = nullptr;
    QLineEdit *m_loginUser = nullptr;
    QLineEdit *m_loginPass = nullptr;
    QPushButton *m_loginBtn = nullptr;
    QLineEdit *m_regName = nullptr;
    QLineEdit *m_regUser = nullptr;
    QLineEdit *m_regPass = nullptr;
    QLineEdit *m_regPass2 = nullptr;
    QPushButton *m_regBtn = nullptr;
};

#endif // LOGINDIALOG_H
