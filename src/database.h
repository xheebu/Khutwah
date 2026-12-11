#ifndef DATABASE_H
#define DATABASE_H

#include <QString>
#include <QSqlDatabase>

class Database
{
public:
    Database();
    ~Database();

    bool initialize(QString *errorMessage = nullptr);

    bool registerUser(const QString &name,
                      const QString &email,
                      const QString &username,
                      const QString &password,
                      QString *errorMessage = nullptr);

    bool authenticateUser(const QString &username,
                          const QString &password,
                          QString *registeredName = nullptr,
                          QString *errorMessage = nullptr);

private:
    QSqlDatabase m_database;

    static QByteArray createSalt(int byteCount = 16);
    static QByteArray hashPassword(const QString &password, const QByteArray &salt);
};

#endif // DATABASE_H
