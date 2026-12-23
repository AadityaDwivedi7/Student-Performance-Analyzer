#ifndef DATABASE_H
#define DATABASE_H

#include <QByteArray>
#include <QCryptographicHash>
#include <QList>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>

struct UserInfo {
    int id = -1;
    QString username;
    QString fullName;
};

struct RecordRow {
    QString semester;
    QString subject;
    double credits = 0.0;
    double marks = 0.0;
};

class Database
{
public:
    Database() = default;
    ~Database() { close(); }
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    QString path() const { return m_path; }

    bool open(const QString &path, QString *error)
    {
        if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
            fail(error, QStringLiteral("The SQLite driver (QSQLITE) is not available in this Qt "
                                       "installation."));
            return false;
        }
        m_path = path;
        m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                         QStringLiteral("student_analyzer_db"));
        m_db.setDatabaseName(path);
        if (!m_db.open()) {
            fail(error, m_db.lastError().text());
            return false;
        }

        const char *const statements[] = {
            "PRAGMA foreign_keys = ON",
            "CREATE TABLE IF NOT EXISTS users ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " username TEXT NOT NULL UNIQUE COLLATE NOCASE,"
            " full_name TEXT NOT NULL,"
            " salt TEXT NOT NULL,"
            " pass_hash TEXT NOT NULL,"
            " iterations INTEGER NOT NULL,"
            " created_at TEXT NOT NULL DEFAULT (datetime('now')))",
            "CREATE TABLE IF NOT EXISTS records ("
            " id INTEGER PRIMARY KEY AUTOINCREMENT,"
            " user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,"
            " semester TEXT NOT NULL,"
            " subject TEXT NOT NULL,"
            " credits REAL NOT NULL,"
            " marks REAL NOT NULL)",
            "CREATE INDEX IF NOT EXISTS idx_records_user ON records(user_id)"};

        QSqlQuery q(m_db);
        for (const char *sql : statements) {
            if (!q.exec(QString::fromLatin1(sql))) {
                fail(error, q.lastError().text());
                return false;
            }
        }
        return true;
    }

    void close()
    {
        if (m_db.isValid()) {
            const QString name = m_db.connectionName();
            m_db.close();
            m_db = QSqlDatabase();
            QSqlDatabase::removeDatabase(name);
        }
    }


    bool registerUser(const QString &username, const QString &fullName, const QString &password,
                      UserInfo *out, QString *error)
    {
        QSqlQuery check(m_db);
        check.prepare(QStringLiteral("SELECT 1 FROM users WHERE username = ?"));
        check.addBindValue(username);
        if (!check.exec()) {
            fail(error, check.lastError().text());
            return false;
        }
        if (check.next()) {
            fail(error, QStringLiteral("That username is already taken."));
            return false;
        }

        QByteArray salt(16, '\0');
        for (int i = 0; i < salt.size(); ++i)
            salt[i] = char(QRandomGenerator::system()->bounded(256));
        const QByteArray hash = pbkdf2(password.toUtf8(), salt, kIterations);

        QSqlQuery ins(m_db);
        ins.prepare(QStringLiteral(
            "INSERT INTO users (username, full_name, salt, pass_hash, iterations) "
            "VALUES (:u, :n, :s, :h, :i)"));
        ins.bindValue(QStringLiteral(":u"), username);
        ins.bindValue(QStringLiteral(":n"), fullName);
        ins.bindValue(QStringLiteral(":s"), QString::fromLatin1(salt.toHex()));
        ins.bindValue(QStringLiteral(":h"), QString::fromLatin1(hash.toHex()));
        ins.bindValue(QStringLiteral(":i"), int(kIterations));
        if (!ins.exec()) {
            fail(error, ins.lastError().text());
            return false;
        }
        if (out) {
            out->id = ins.lastInsertId().toInt();
            out->username = username;
            out->fullName = fullName;
        }
        return true;
    }

    bool authenticate(const QString &username, const QString &password, UserInfo *out,
                      QString *error)
    {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "SELECT id, username, full_name, salt, pass_hash, iterations "
            "FROM users WHERE username = ?"));
        q.addBindValue(username);
        if (!q.exec()) {
            fail(error, q.lastError().text());
            return false;
        }

        const QString badLogin = QStringLiteral("Incorrect username or password.");
        if (!q.next()) {
            pbkdf2(password.toUtf8(), QByteArray(16, 'x'), kIterations);
            fail(error, badLogin);
            return false;
        }

        const QByteArray salt = QByteArray::fromHex(q.value(3).toString().toLatin1());
        const QByteArray expected = QByteArray::fromHex(q.value(4).toString().toLatin1());
        const QByteArray actual = pbkdf2(password.toUtf8(), salt, q.value(5).toInt());
        if (!constantTimeEqual(actual, expected)) {
            fail(error, badLogin);
            return false;
        }
        if (out) {
            out->id = q.value(0).toInt();
            out->username = q.value(1).toString();
            out->fullName = q.value(2).toString();
        }
        return true;
    }



    bool loadRecords(int userId, QList<RecordRow> *out, QString *error)
    {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "SELECT semester, subject, credits, marks FROM records "
            "WHERE user_id = ? ORDER BY id"));
        q.addBindValue(userId);
        if (!q.exec()) {
            fail(error, q.lastError().text());
            return false;
        }
        out->clear();
        while (q.next()) {
            RecordRow r;
            r.semester = q.value(0).toString();
            r.subject = q.value(1).toString();
            r.credits = q.value(2).toDouble();
            r.marks = q.value(3).toDouble();
            out->append(r);
        }
        return true;
    }

    bool saveRecords(int userId, const QList<RecordRow> &rows, QString *error)
    {
        if (!m_db.transaction()) {
            fail(error, m_db.lastError().text());
            return false;
        }

        QSqlQuery del(m_db);
        del.prepare(QStringLiteral("DELETE FROM records WHERE user_id = ?"));
        del.addBindValue(userId);
        if (!del.exec()) {
            fail(error, del.lastError().text());
            m_db.rollback();
            return false;
        }

        QSqlQuery ins(m_db);
        ins.prepare(QStringLiteral(
            "INSERT INTO records (user_id, semester, subject, credits, marks) "
            "VALUES (:u, :s, :n, :c, :m)"));
        for (const RecordRow &r : rows) {
            ins.bindValue(QStringLiteral(":u"), userId);
            ins.bindValue(QStringLiteral(":s"), r.semester);
            ins.bindValue(QStringLiteral(":n"), r.subject);
            ins.bindValue(QStringLiteral(":c"), r.credits);
            ins.bindValue(QStringLiteral(":m"), r.marks);
            if (!ins.exec()) {
                fail(error, ins.lastError().text());
                m_db.rollback();
                return false;
            }
        }

        if (!m_db.commit()) {
            fail(error, m_db.lastError().text());
            m_db.rollback();
            return false;
        }
        return true;
    }

private:
    enum { kIterations = 100000 };

    static void fail(QString *error, const QString &message)
    {
        if (error)
            *error = message;
    }


    static QByteArray pbkdf2(const QByteArray &password, const QByteArray &salt, int iterations)
    {
        QByteArray u = QMessageAuthenticationCode::hash(
            salt + QByteArray::fromHex("00000001"), password, QCryptographicHash::Sha256);
        QByteArray t = u;
        for (int i = 1; i < iterations; ++i) {
            u = QMessageAuthenticationCode::hash(u, password, QCryptographicHash::Sha256);
            for (int j = 0; j < t.size(); ++j)
                t[j] = char(t[j] ^ u[j]);
        }
        return t;
    }

    static bool constantTimeEqual(const QByteArray &a, const QByteArray &b)
    {
        if (a.size() != b.size())
            return false;
        unsigned char diff = 0;
        for (int i = 0; i < a.size(); ++i)
            diff |= static_cast<unsigned char>(a[i] ^ b[i]);
        return diff == 0;
    }

    QSqlDatabase m_db;
    QString m_path;
};

#endif // DATABASE_H
