#include "database.h"

#include <QCryptographicHash>
#include <QDir>
#include <QRandomGenerator>
#include <QStandardPaths>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QPasswordDigestor>

namespace {
constexpr int PBKDF2_ITERATIONS = 250000;
constexpr int PASSWORD_HASH_BYTES = 32;

void setError(QString *destination, const QString &message)
{
    if (destination)
        *destination = message;
}
}

Database::Database()
{
}

Database::~Database()
{
    if (m_database.isValid()) {
        const QString connectionName = m_database.connectionName();
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(connectionName);
    }
}

bool Database::initialize(QString *errorMessage)
{
    const QString appDataDirectory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

    if (appDataDirectory.isEmpty() || !QDir().mkpath(appDataDirectory)) {
        setError(errorMessage, QStringLiteral("Khutwah could not create its local data folder."));
        return false;
    }

    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"));
    m_database.setDatabaseName(appDataDirectory + QStringLiteral("/khutwah.db"));

    if (!m_database.open()) {
        setError(errorMessage, QStringLiteral("Could not open the local database: %1")
                                  .arg(m_database.lastError().text()));
        return false;
    }

    QSqlQuery query(m_database);
    const QString createTable = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT, "
        "name TEXT NOT NULL, "
        "email TEXT NOT NULL COLLATE NOCASE UNIQUE, "
        "username TEXT NOT NULL COLLATE NOCASE UNIQUE, "
        "salt TEXT NOT NULL, "
        "password_hash TEXT NOT NULL, "
        "created_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP"
        ")");

    if (!query.exec(createTable)) {
        setError(errorMessage, QStringLiteral("Could not create the users table: %1")
                                  .arg(query.lastError().text()));
        return false;
    }

    return true;
}

QByteArray Database::createSalt(int byteCount)
{
    QByteArray salt;
    salt.resize(byteCount);

    QRandomGenerator *random = QRandomGenerator::system();
    for (int i = 0; i < byteCount; ++i) {
        if (i % 4 == 0) {
            const quint32 value = random->generate();
            for (int j = 0; j < 4 && i + j < byteCount; ++j)
                salt[i + j] = static_cast<char>((value >> (j * 8)) & 0xFF);
            i += 3;
        }
    }

    return salt;
}

QByteArray Database::hashPassword(const QString &password, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(
        QCryptographicHash::Sha256,
        password.toUtf8(),
        salt,
        PBKDF2_ITERATIONS,
        PASSWORD_HASH_BYTES);
}

bool Database::registerUser(const QString &name,
                            const QString &email,
                            const QString &username,
                            const QString &password,
                            QString *errorMessage)
{
    const QByteArray salt = createSalt();
    const QByteArray passwordHash = hashPassword(password, salt);

    if (passwordHash.isEmpty()) {
        setError(errorMessage, QStringLiteral("Password protection could not be initialized."));
        return false;
    }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO users (name, email, username, salt, password_hash) "
        "VALUES (:name, :email, :username, :salt, :password_hash)"));
    query.bindValue(QStringLiteral(":name"), name.trimmed());
    query.bindValue(QStringLiteral(":email"), email.trimmed());
    query.bindValue(QStringLiteral(":username"), username.trimmed());
    query.bindValue(QStringLiteral(":salt"), QString::fromLatin1(salt.toHex()));
    query.bindValue(QStringLiteral(":password_hash"), QString::fromLatin1(passwordHash.toHex()));

    if (!query.exec()) {
        const QString databaseError = query.lastError().text();
        if (databaseError.contains(QStringLiteral("UNIQUE constraint failed"), Qt::CaseInsensitive)) {
            setError(errorMessage, QStringLiteral("That username or email is already registered."));
        } else {
            setError(errorMessage, QStringLiteral("Account could not be created: %1").arg(databaseError));
        }
        return false;
    }

    return true;
}

bool Database::authenticateUser(const QString &username,
                                const QString &password,
                                QString *registeredName,
                                QString *errorMessage)
{
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "SELECT name, salt, password_hash FROM users WHERE username = :username COLLATE NOCASE"));
    query.bindValue(QStringLiteral(":username"), username.trimmed());

    if (!query.exec()) {
        setError(errorMessage, QStringLiteral("Login check failed: %1")
                                  .arg(query.lastError().text()));
        return false;
    }

    if (!query.next()) {
        setError(errorMessage, QStringLiteral("Incorrect username or password."));
        return false;
    }

    const QString name = query.value(0).toString();
    const QByteArray salt = QByteArray::fromHex(query.value(1).toString().toLatin1());
    const QByteArray savedHash = QByteArray::fromHex(query.value(2).toString().toLatin1());
    const QByteArray enteredHash = hashPassword(password, salt);

    if (enteredHash.isEmpty() || enteredHash != savedHash) {
        setError(errorMessage, QStringLiteral("Incorrect username or password."));
        return false;
    }

    if (registeredName)
        *registeredName = name;

    return true;
}
