#ifndef DATABASE_H
#define DATABASE_H

#include <QDate>
#include <QSqlDatabase>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

// SQLite-backed storage for Khutwah.
//
// Every method that can fail takes an optional `QString *errorMessage`
// that receives a message safe to show to the user.
class Database
{
public:
    static constexpr int MinPasswordLength = 8;

    struct UserInfo {
        int id = 0;
        QString name;
        QString role; // "User" or "Admin"
    };

    Database();
    ~Database();
    Q_DISABLE_COPY(Database)

    bool initialize(QString *errorMessage = nullptr);

    // --- Accounts ----------------------------------------------------------
    bool registerUser(const QString &name,
                      const QString &email,
                      const QString &username,
                      const QString &password,
                      QString *errorMessage = nullptr);

    // `username` may be either the username or the email address.
    bool authenticateUser(const QString &username,
                          const QString &password,
                          UserInfo *user = nullptr,
                          QString *errorMessage = nullptr);

    QVariantMap getUserProfile(int userId, QString *errorMessage = nullptr);

    bool updateUserProfile(int userId,
                           const QString &name,
                           const QString &email,
                           const QString &username,
                           QString *errorMessage = nullptr);

    bool changePassword(int userId,
                        const QString &currentPassword,
                        const QString &newPassword,
                        QString *errorMessage = nullptr);

    // --- Prayers -----------------------------------------------------------
    QVariantList getDailyPrayers(int userId, const QDate &date,
                                 QString *errorMessage = nullptr);

    bool markPrayer(int userId, int prayerId, const QDate &date,
                    const QString &completedAtIso,
                    QString *errorMessage = nullptr);

    bool undoPrayer(int userId, int prayerId, const QDate &date,
                    QString *errorMessage = nullptr);

    QVariantMap getPrayerStatistics(int userId, const QDate &from, const QDate &to,
                                    QString *errorMessage = nullptr);

    QVariantList getPrayerHistory(int userId, const QDate &from, const QDate &to,
                                  QString *errorMessage = nullptr);

    // --- Challenge templates (admin) ---------------------------------------
    QVariantList getAvailableChallenges(QString *errorMessage = nullptr);
    QVariantList getAllChallenges(QString *errorMessage = nullptr);
    QVariantMap getChallengeById(int challengeId, QString *errorMessage = nullptr);

    bool createChallenge(const QString &title,
                         const QString &description,
                         const QString &goalType,
                         const QString &unit,
                         bool active,
                         int *newId = nullptr,
                         QString *errorMessage = nullptr);

    bool updateChallenge(int id,
                         const QString &title,
                         const QString &description,
                         const QString &goalType,
                         const QString &unit,
                         bool active,
                         QString *errorMessage = nullptr);

    bool setChallengeActive(int id, bool active, QString *errorMessage = nullptr);
    bool deleteChallenge(int id, QString *errorMessage = nullptr);

    // --- User challenge attempts -------------------------------------------
    bool startUserChallenge(int userId,
                            int challengeId,
                            double targetValue,
                            int durationDays,
                            int *newId = nullptr,
                            QString *errorMessage = nullptr);

    // An empty `status` returns attempts of every status.
    QVariantList getUserChallenges(int userId,
                                   const QString &status = QString(),
                                   const QDate &today = QDate::currentDate(),
                                   QString *errorMessage = nullptr);

    QVariantMap getUserChallengeById(int userId, int attemptId,
                                     QString *errorMessage = nullptr);

    bool updateUserChallenge(int userId,
                             int attemptId,
                             double targetValue,
                             int durationDays,
                             QString *errorMessage = nullptr);

    bool abandonUserChallenge(int userId, int attemptId,
                              QString *errorMessage = nullptr);

    QVariantMap getDailyChallengeProgress(int userId, int attemptId, const QDate &date,
                                          QString *errorMessage = nullptr);

    QVariantList getChallengeProgress(int userId, int attemptId,
                                      QString *errorMessage = nullptr);

    bool saveDailyChallengeProgress(int userId,
                                    int attemptId,
                                    const QDate &date,
                                    double value,
                                    const QString &notes = QString(),
                                    QString *errorMessage = nullptr);

    // --- Admin overview ----------------------------------------------------
    QVariantMap getAdminDashboardStatistics(QString *errorMessage = nullptr);
    QVariantList getAllUsers(QString *errorMessage = nullptr);

    QVariantMap getAdminPrayerStatistics(const QDate &from, const QDate &to,
                                         QString *errorMessage = nullptr);

    QVariantList getAdminChallengeStatistics(QString *errorMessage = nullptr);

private:
    QVariantList queryToList(const QString &sql, const QVariantMap &bindings = {},
                             QString *errorMessage = nullptr) const;
    QVariantMap queryToMap(const QString &sql, const QVariantMap &bindings = {},
                           QString *errorMessage = nullptr) const;
    bool execute(const QString &sql, const QVariantMap &bindings = {},
                 QString *errorMessage = nullptr,
                 QVariant *lastInsertId = nullptr) const;

    QVariantMap prayerStatistics(const QDate &from, const QDate &to,
                                 const QVariant &userId, QString *errorMessage) const;

    QString m_connectionName;
    QSqlDatabase m_database;
};

#endif // DATABASE_H
