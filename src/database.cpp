#include "database.h"

#include <QCryptographicHash>
#include <QDir>
#include <QPasswordDigestor> // Qt6::Network
#include <QRandomGenerator>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QUuid>

using namespace Qt::StringLiterals;

namespace {

constexpr int Pbkdf2Iterations = 250000;
constexpr int PasswordHashBytes = 32;
constexpr int SaltBytes = 16;

// ---- small helpers ---------------------------------------------------------

void setError(QString *destination, const QString &message)
{
    if (destination)
        *destination = message;
}

// Reports `queryError` if a query failed, otherwise the "nothing found" message.
void setErrorOr(QString *destination, const QString &queryError, const QString &fallback)
{
    setError(destination, queryError.isEmpty() ? fallback : queryError);
}

QString isoDate(const QDate &date)
{
    return date.toString(Qt::ISODate);
}

// Trimmed text, or SQL NULL when nothing is left.
QVariant nullIfEmpty(const QString &text)
{
    const QString trimmed = text.trimmed();
    return trimmed.isEmpty() ? QVariant() : QVariant(trimmed);
}

void bindMap(QSqlQuery &query, const QVariantMap &values)
{
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        query.bindValue(u':' + it.key(), it.value());
}

// ---- passwords -------------------------------------------------------------

QByteArray createSalt()
{
    quint32 words[SaltBytes / sizeof(quint32)];
    QRandomGenerator::system()->fillRange(words);
    return QByteArray(reinterpret_cast<const char *>(words), sizeof(words));
}

QByteArray hashPassword(const QString &password, const QByteArray &salt)
{
    return QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                              salt, Pbkdf2Iterations, PasswordHashBytes);
}

bool equalConstantTime(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    unsigned char diff = 0;
    for (qsizetype i = 0; i < a.size(); ++i)
        diff |= static_cast<unsigned char>(a.at(i) ^ b.at(i));
    return diff == 0;
}

struct Credentials {
    QString saltHex;
    QString hashHex;
};

Credentials makeCredentials(const QString &password)
{
    const QByteArray salt = createSalt();
    const QByteArray hash = hashPassword(password, salt);
    if (hash.isEmpty())
        return {};
    return {QString::fromLatin1(salt.toHex()), QString::fromLatin1(hash.toHex())};
}

bool verifyPassword(const QString &password, const QString &saltHex, const QString &hashHex)
{
    const QByteArray salt = QByteArray::fromHex(saltHex.toLatin1());
    const QByteArray saved = QByteArray::fromHex(hashHex.toLatin1());
    return equalConstantTime(hashPassword(password, salt), saved);
}

// ---- validation ------------------------------------------------------------

bool isUniqueViolation(const QString &sqlError)
{
    return sqlError.contains(u"UNIQUE"_s, Qt::CaseInsensitive);
}

bool isValidChallenge(const QString &title, const QString &goalType, const QString &unit)
{
    if (title.trimmed().isEmpty())
        return false;
    if (goalType == "Completion"_L1)
        return true;
    return (goalType == "Quantity"_L1 || goalType == "Duration"_L1)
           && !unit.trimmed().isEmpty();
}

QVariantMap challengeBindings(const QString &title, const QString &description,
                              const QString &goalType, const QString &unit, bool active)
{
    const bool completion = goalType == "Completion"_L1;
    return {{u"title"_s, title.trimmed()},
            {u"description"_s, nullIfEmpty(description)},
            {u"type"_s, goalType},
            {u"unit"_s, completion ? QVariant() : nullIfEmpty(unit)},
            {u"active"_s, active ? 1 : 0}};
}

// ---- SQL -------------------------------------------------------------------

const QStringList &schema()
{
    static const QStringList statements = {
        uR"sql(
CREATE TABLE IF NOT EXISTS Users (
    Id            INTEGER PRIMARY KEY AUTOINCREMENT,
    name          TEXT NOT NULL,
    userRole      TEXT NOT NULL DEFAULT 'User' CHECK(userRole IN ('User','Admin')),
    email         TEXT NOT NULL COLLATE NOCASE UNIQUE,
    username      TEXT NOT NULL COLLATE NOCASE UNIQUE,
    salt          TEXT NOT NULL,
    password_hash TEXT NOT NULL,
    created_at    TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
))sql"_s,
        uR"sql(
CREATE TABLE IF NOT EXISTS Prayers (
    ID         INTEGER PRIMARY KEY AUTOINCREMENT,
    PrayerName TEXT NOT NULL UNIQUE
))sql"_s,
        uR"sql(
CREATE TABLE IF NOT EXISTS PrayerRecords (
    ID           INTEGER PRIMARY KEY AUTOINCREMENT,
    UserID       INTEGER NOT NULL,
    PrayerID     INTEGER NOT NULL,
    PrayerDate   TEXT NOT NULL,
    PrayerStatus TEXT NOT NULL CHECK(PrayerStatus IN ('Completed','Missed','Excused')),
    PrayerTime   TEXT NULL,
    Notes        TEXT NULL,
    FOREIGN KEY(UserID)   REFERENCES Users(Id) ON DELETE CASCADE,
    FOREIGN KEY(PrayerID) REFERENCES Prayers(ID),
    UNIQUE(UserID, PrayerID, PrayerDate)
))sql"_s,
        uR"sql(
CREATE TABLE IF NOT EXISTS Challenges (
    ID          INTEGER PRIMARY KEY AUTOINCREMENT,
    Title       TEXT NOT NULL,
    Description TEXT NULL,
    GoalType    TEXT NOT NULL CHECK(GoalType IN ('Quantity','Duration','Completion')),
    Unit        TEXT NULL,
    IsActive    INTEGER NOT NULL DEFAULT 1 CHECK(IsActive IN (0,1)),
    CreatedAt   TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CHECK((GoalType = 'Completion' AND Unit IS NULL)
       OR (GoalType IN ('Quantity','Duration') AND Unit IS NOT NULL AND length(trim(Unit)) > 0))
))sql"_s,
        uR"sql(
CREATE TABLE IF NOT EXISTS UserChallenges (
    ID               INTEGER PRIMARY KEY AUTOINCREMENT,
    UserID           INTEGER NOT NULL,
    ChallengeID      INTEGER NOT NULL,
    TargetValue      REAL NULL CHECK(TargetValue IS NULL OR TargetValue > 0),
    DurationDays     INTEGER NOT NULL CHECK(DurationDays > 0),
    JoinedAt         TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    CompletionStatus TEXT NOT NULL DEFAULT 'In Progress'
                     CHECK(CompletionStatus IN ('In Progress','Completed','Abandoned')),
    CompletedAt      TEXT NULL,
    FOREIGN KEY(UserID)      REFERENCES Users(Id) ON DELETE CASCADE,
    FOREIGN KEY(ChallengeID) REFERENCES Challenges(ID)
))sql"_s,
        uR"sql(
CREATE TABLE IF NOT EXISTS ChallengeProgress (
    ID              INTEGER PRIMARY KEY AUTOINCREMENT,
    UserChallengeID INTEGER NOT NULL,
    ProgressDate    TEXT NOT NULL,
    ProgressValue   REAL NOT NULL DEFAULT 0 CHECK(ProgressValue >= 0),
    Notes           TEXT NULL,
    FOREIGN KEY(UserChallengeID) REFERENCES UserChallenges(ID) ON DELETE CASCADE,
    UNIQUE(UserChallengeID, ProgressDate)
))sql"_s,
        u"CREATE INDEX IF NOT EXISTS IX_PrayerRecords_UserDate "
        "ON PrayerRecords(UserID, PrayerDate)"_s,
        u"CREATE INDEX IF NOT EXISTS IX_UserChallenges_UserStatus "
        "ON UserChallenges(UserID, CompletionStatus)"_s,
        u"CREATE INDEX IF NOT EXISTS IX_ChallengeProgress_AttemptDate "
        "ON ChallengeProgress(UserChallengeID, ProgressDate)"_s,
    };
    return statements;
}

// Shared by getUserChallenges() and getUserChallengeById().
const QString UserChallengeSelect = uR"sql(SELECT
    UC.ID AS UserChallengeID, UC.UserID, UC.ChallengeID,
    C.Title, C.Description, C.GoalType, C.Unit,
    UC.TargetValue, UC.DurationDays, UC.JoinedAt,
    date(UC.JoinedAt) AS StartDate,
    date(date(UC.JoinedAt), '+' || (UC.DurationDays - 1) || ' days') AS EndDate,
    UC.CompletionStatus, UC.CompletedAt)sql"_s;

const QString ProgressSelect = u"SELECT CP.ID, CP.UserChallengeID, CP.ProgressDate, "
                                "CP.ProgressValue, CP.Notes"_s;

} // namespace

// ---- lifecycle -------------------------------------------------------------

Database::Database()
    : m_connectionName(u"khutwah_%1"_s.arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
{
}

Database::~Database()
{
    if (m_database.isValid()) {
        m_database.close();
        m_database = QSqlDatabase(); // release the handle before removing the connection
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool Database::initialize(QString *errorMessage)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        setError(errorMessage, u"Khutwah could not create its local data folder."_s);
        return false;
    }

    if (!m_database.isValid()) {
        m_database = QSqlDatabase::addDatabase(u"QSQLITE"_s, m_connectionName);
        m_database.setDatabaseName(folder + u"/khutwah.db"_s);
    }
    if (!m_database.isOpen() && !m_database.open()) {
        setError(errorMessage,
                 u"Could not open database: %1"_s.arg(m_database.lastError().text()));
        return false;
    }

    QString error;
    // Must run outside a transaction, so it comes before transaction().
    if (!execute(u"PRAGMA foreign_keys=ON"_s, {}, &error)) {
        setError(errorMessage, error);
        return false;
    }

    if (!m_database.transaction()) {
        setError(errorMessage, m_database.lastError().text());
        return false;
    }

    bool ok = true;
    for (const QString &statement : schema()) {
        if (!(ok = execute(statement, {}, &error)))
            break;
    }
    for (const QString &name : {u"Fajr"_s, u"Dhuhr"_s, u"Asr"_s, u"Maghrib"_s, u"Isha"_s}) {
        if (!ok)
            break;
        ok = execute(u"INSERT OR IGNORE INTO Prayers(PrayerName) VALUES(:name)"_s,
                     {{u"name"_s, name}}, &error);
    }
    if (!ok) {
        m_database.rollback();
        setError(errorMessage, error);
        return false;
    }

    if (!m_database.commit()) {
        setError(errorMessage, m_database.lastError().text());
        return false;
    }
    return true;
}

// ---- query plumbing --------------------------------------------------------

QVariantList Database::queryToList(const QString &sql, const QVariantMap &bindings,
                                   QString *errorMessage) const
{
    QVariantList result;
    QSqlQuery query(m_database);
    query.prepare(sql);
    bindMap(query, bindings);
    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return result;
    }

    const QSqlRecord record = query.record();
    while (query.next()) {
        QVariantMap row;
        for (int i = 0; i < record.count(); ++i)
            row.insert(record.fieldName(i), query.value(i));
        result.append(row);
    }
    return result;
}

QVariantMap Database::queryToMap(const QString &sql, const QVariantMap &bindings,
                                 QString *errorMessage) const
{
    const QVariantList rows = queryToList(sql, bindings, errorMessage);
    return rows.isEmpty() ? QVariantMap() : rows.first().toMap();
}

bool Database::execute(const QString &sql, const QVariantMap &bindings,
                       QString *errorMessage, QVariant *lastInsertId) const
{
    QSqlQuery query(m_database);
    query.prepare(sql);
    bindMap(query, bindings);
    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return false;
    }
    if (lastInsertId)
        *lastInsertId = query.lastInsertId();
    return true;
}

// ---- accounts --------------------------------------------------------------

bool Database::registerUser(const QString &name, const QString &email,
                            const QString &username, const QString &password,
                            QString *errorMessage)
{
    if (name.trimmed().isEmpty() || email.trimmed().isEmpty()
        || username.trimmed().isEmpty() || password.isEmpty()) {
        setError(errorMessage, u"All registration fields are required."_s);
        return false;
    }
    if (password.size() < MinPasswordLength) {
        setError(errorMessage, u"Use a password with at least %1 characters."_s
                                   .arg(MinPasswordLength));
        return false;
    }

    const Credentials credentials = makeCredentials(password);
    if (credentials.hashHex.isEmpty()) {
        setError(errorMessage, u"Password hashing could not be initialized."_s);
        return false;
    }

    QString error;
    if (!execute(u"INSERT INTO Users(name, userRole, email, username, salt, password_hash) "
                 "VALUES(:name, 'User', :email, :username, :salt, :hash)"_s,
                 {{u"name"_s, name.trimmed()},
                  {u"email"_s, email.trimmed()},
                  {u"username"_s, username.trimmed()},
                  {u"salt"_s, credentials.saltHex},
                  {u"hash"_s, credentials.hashHex}},
                 &error)) {
        setError(errorMessage, isUniqueViolation(error)
                                   ? u"That username or email is already registered."_s
                                   : error);
        return false;
    }
    return true;
}

bool Database::authenticateUser(const QString &username, const QString &password,
                                UserInfo *user, QString *errorMessage)
{
    QString error;
    const QVariantMap row = queryToMap(
        u"SELECT Id, name, userRole, salt, password_hash FROM Users "
        "WHERE username = :login OR email = :login LIMIT 1"_s,
        {{u"login"_s, username.trimmed()}}, &error);

    if (!error.isEmpty()) {
        setError(errorMessage, error);
        return false;
    }
    if (row.isEmpty()
        || !verifyPassword(password, row.value(u"salt"_s).toString(),
                           row.value(u"password_hash"_s).toString())) {
        setError(errorMessage, u"Incorrect username/email or password."_s);
        return false;
    }

    if (user) {
        user->id = row.value(u"Id"_s).toInt();
        user->name = row.value(u"name"_s).toString();
        user->role = row.value(u"userRole"_s).toString();
    }
    return true;
}

QVariantMap Database::getUserProfile(int userId, QString *errorMessage)
{
    return queryToMap(u"SELECT Id, name, email, username, userRole, created_at "
                      "FROM Users WHERE Id = :id"_s,
                      {{u"id"_s, userId}}, errorMessage);
}

bool Database::updateUserProfile(int userId, const QString &name, const QString &email,
                                 const QString &username, QString *errorMessage)
{
    if (name.trimmed().isEmpty() || email.trimmed().isEmpty() || username.trimmed().isEmpty()) {
        setError(errorMessage, u"Name, email, and username are required."_s);
        return false;
    }

    QString error;
    if (!execute(u"UPDATE Users SET name = :name, email = :email, username = :username "
                 "WHERE Id = :id"_s,
                 {{u"name"_s, name.trimmed()},
                  {u"email"_s, email.trimmed()},
                  {u"username"_s, username.trimmed()},
                  {u"id"_s, userId}},
                 &error)) {
        setError(errorMessage, isUniqueViolation(error)
                                   ? u"That username or email is already registered."_s
                                   : error);
        return false;
    }
    return true;
}

bool Database::changePassword(int userId, const QString &currentPassword,
                              const QString &newPassword, QString *errorMessage)
{
    QString error;
    const QVariantMap row = queryToMap(
        u"SELECT salt, password_hash FROM Users WHERE Id = :id"_s,
        {{u"id"_s, userId}}, &error);
    if (row.isEmpty()) {
        setErrorOr(errorMessage, error, u"User was not found."_s);
        return false;
    }
    if (!verifyPassword(currentPassword, row.value(u"salt"_s).toString(),
                        row.value(u"password_hash"_s).toString())) {
        setError(errorMessage, u"Current password is incorrect."_s);
        return false;
    }
    if (newPassword.size() < MinPasswordLength) {
        setError(errorMessage, u"New password must contain at least %1 characters."_s
                                   .arg(MinPasswordLength));
        return false;
    }

    const Credentials credentials = makeCredentials(newPassword);
    if (credentials.hashHex.isEmpty()) {
        setError(errorMessage, u"Password hashing could not be initialized."_s);
        return false;
    }
    return execute(u"UPDATE Users SET salt = :salt, password_hash = :hash WHERE Id = :id"_s,
                   {{u"salt"_s, credentials.saltHex},
                    {u"hash"_s, credentials.hashHex},
                    {u"id"_s, userId}},
                   errorMessage);
}

// ---- prayers ---------------------------------------------------------------

QVariantList Database::getDailyPrayers(int userId, const QDate &date, QString *errorMessage)
{
    return queryToList(
        u"SELECT P.ID AS PrayerID, P.PrayerName, "
        "       COALESCE(PR.PrayerStatus, 'Pending') AS PrayerStatus, PR.PrayerTime, PR.Notes "
        "FROM Prayers P "
        "LEFT JOIN PrayerRecords PR "
        "       ON PR.PrayerID = P.ID AND PR.UserID = :uid AND PR.PrayerDate = :date "
        "ORDER BY P.ID"_s,
        {{u"uid"_s, userId}, {u"date"_s, isoDate(date)}}, errorMessage);
}

bool Database::markPrayer(int userId, int prayerId, const QDate &date,
                          const QString &completedAtIso, QString *errorMessage)
{
    return execute(
        u"INSERT INTO PrayerRecords(UserID, PrayerID, PrayerDate, PrayerStatus, PrayerTime) "
        "VALUES(:uid, :pid, :date, 'Completed', :time) "
        "ON CONFLICT(UserID, PrayerID, PrayerDate) DO UPDATE SET "
        "    PrayerStatus = 'Completed', PrayerTime = excluded.PrayerTime"_s,
        {{u"uid"_s, userId}, {u"pid"_s, prayerId},
         {u"date"_s, isoDate(date)}, {u"time"_s, completedAtIso}},
        errorMessage);
}

bool Database::undoPrayer(int userId, int prayerId, const QDate &date, QString *errorMessage)
{
    return execute(
        u"DELETE FROM PrayerRecords "
        "WHERE UserID = :uid AND PrayerID = :pid AND PrayerDate = :date "
        "  AND PrayerStatus = 'Completed'"_s,
        {{u"uid"_s, userId}, {u"pid"_s, prayerId}, {u"date"_s, isoDate(date)}},
        errorMessage);
}

QVariantMap Database::prayerStatistics(const QDate &from, const QDate &to,
                                       const QVariant &userId, QString *errorMessage) const
{
    QString sql =
        u"SELECT COALESCE(SUM(PrayerStatus = 'Completed'), 0) AS CompletedCount, "
        "       COALESCE(SUM(PrayerStatus = 'Missed'), 0)    AS MissedCount, "
        "       COALESCE(SUM(PrayerStatus = 'Excused'), 0)   AS ExcusedCount, "
        "       COUNT(*)                                     AS RecordedCount "
        "FROM PrayerRecords WHERE PrayerDate BETWEEN :from AND :to"_s;
    QVariantMap bindings{{u"from"_s, isoDate(from)}, {u"to"_s, isoDate(to)}};

    if (userId.isValid()) {
        sql += u" AND UserID = :uid"_s;
        bindings.insert(u"uid"_s, userId);
    }
    return queryToMap(sql, bindings, errorMessage);
}

QVariantMap Database::getPrayerStatistics(int userId, const QDate &from, const QDate &to,
                                          QString *errorMessage)
{
    return prayerStatistics(from, to, userId, errorMessage);
}

QVariantList Database::getPrayerHistory(int userId, const QDate &from, const QDate &to,
                                        QString *errorMessage)
{
    return queryToList(
        u"SELECT PR.ID, PR.PrayerDate, PR.PrayerStatus, PR.PrayerTime, PR.Notes, "
        "       P.ID AS PrayerID, P.PrayerName "
        "FROM PrayerRecords PR JOIN Prayers P ON P.ID = PR.PrayerID "
        "WHERE PR.UserID = :uid AND PR.PrayerDate BETWEEN :from AND :to "
        "ORDER BY PR.PrayerDate DESC, P.ID"_s,
        {{u"uid"_s, userId}, {u"from"_s, isoDate(from)}, {u"to"_s, isoDate(to)}},
        errorMessage);
}

// ---- challenge templates ---------------------------------------------------

QVariantList Database::getAvailableChallenges(QString *errorMessage)
{
    return queryToList(u"SELECT ID, Title, Description, GoalType, Unit, IsActive, CreatedAt "
                       "FROM Challenges WHERE IsActive = 1 ORDER BY Title"_s,
                       {}, errorMessage);
}

QVariantList Database::getAllChallenges(QString *errorMessage)
{
    return queryToList(u"SELECT ID, Title, Description, GoalType, Unit, IsActive, CreatedAt "
                       "FROM Challenges ORDER BY CreatedAt DESC"_s,
                       {}, errorMessage);
}

QVariantMap Database::getChallengeById(int challengeId, QString *errorMessage)
{
    return queryToMap(u"SELECT * FROM Challenges WHERE ID = :id"_s,
                      {{u"id"_s, challengeId}}, errorMessage);
}

bool Database::createChallenge(const QString &title, const QString &description,
                               const QString &goalType, const QString &unit, bool active,
                               int *newId, QString *errorMessage)
{
    if (!isValidChallenge(title, goalType, unit)) {
        setError(errorMessage, u"Enter a title, valid goal type, and a unit where required."_s);
        return false;
    }

    QVariant id;
    if (!execute(u"INSERT INTO Challenges(Title, Description, GoalType, Unit, IsActive) "
                 "VALUES(:title, :description, :type, :unit, :active)"_s,
                 challengeBindings(title, description, goalType, unit, active),
                 errorMessage, &id))
        return false;

    if (newId)
        *newId = id.toInt();
    return true;
}

bool Database::updateChallenge(int id, const QString &title, const QString &description,
                               const QString &goalType, const QString &unit, bool active,
                               QString *errorMessage)
{
    if (!isValidChallenge(title, goalType, unit)) {
        setError(errorMessage, u"Enter a title, valid goal type, and a unit where required."_s);
        return false;
    }

    QVariantMap bindings = challengeBindings(title, description, goalType, unit, active);
    bindings.insert(u"id"_s, id);
    return execute(u"UPDATE Challenges SET Title = :title, Description = :description, "
                   "GoalType = :type, Unit = :unit, IsActive = :active WHERE ID = :id"_s,
                   bindings, errorMessage);
}

bool Database::setChallengeActive(int id, bool active, QString *errorMessage)
{
    return execute(u"UPDATE Challenges SET IsActive = :active WHERE ID = :id"_s,
                   {{u"active"_s, active ? 1 : 0}, {u"id"_s, id}}, errorMessage);
}

bool Database::deleteChallenge(int id, QString *errorMessage)
{
    QString error;
    const QVariantMap row = queryToMap(
        u"SELECT COUNT(*) AS Attempts FROM UserChallenges WHERE ChallengeID = :id"_s,
        {{u"id"_s, id}}, &error);
    if (row.isEmpty()) {
        setErrorOr(errorMessage, error, u"Challenge was not found."_s);
        return false;
    }
    if (row.value(u"Attempts"_s).toInt() > 0) {
        setError(errorMessage,
                 u"Users have joined this challenge. Deactivate it instead of deleting it."_s);
        return false;
    }
    return execute(u"DELETE FROM Challenges WHERE ID = :id"_s, {{u"id"_s, id}}, errorMessage);
}

// ---- user challenge attempts -----------------------------------------------

bool Database::startUserChallenge(int userId, int challengeId, double targetValue,
                                  int durationDays, int *newId, QString *errorMessage)
{
    if (durationDays <= 0) {
        setError(errorMessage, u"Duration must be greater than zero."_s);
        return false;
    }

    QString error;
    const QVariantMap challenge = queryToMap(
        u"SELECT GoalType, IsActive FROM Challenges WHERE ID = :id"_s,
        {{u"id"_s, challengeId}}, &error);
    if (challenge.isEmpty()) {
        setErrorOr(errorMessage, error, u"Challenge was not found."_s);
        return false;
    }
    if (!challenge.value(u"IsActive"_s).toBool()) {
        setError(errorMessage, u"This challenge is inactive."_s);
        return false;
    }

    const bool completion = challenge.value(u"GoalType"_s).toString() == "Completion"_L1;
    if (!completion && targetValue <= 0) {
        setError(errorMessage, u"A positive daily target is required."_s);
        return false;
    }

    QVariant id;
    if (!execute(u"INSERT INTO UserChallenges(UserID, ChallengeID, TargetValue, DurationDays) "
                 "VALUES(:uid, :cid, :target, :days)"_s,
                 {{u"uid"_s, userId},
                  {u"cid"_s, challengeId},
                  {u"target"_s, completion ? QVariant() : QVariant(targetValue)},
                  {u"days"_s, durationDays}},
                 errorMessage, &id))
        return false;

    if (newId)
        *newId = id.toInt();
    return true;
}

QVariantList Database::getUserChallenges(int userId, const QString &status,
                                         const QDate &today, QString *errorMessage)
{
    QString sql = UserChallengeSelect
                  + u", COALESCE(CP.ProgressValue, 0) AS TodayProgress "
                    "FROM UserChallenges UC "
                    "JOIN Challenges C ON C.ID = UC.ChallengeID "
                    "LEFT JOIN ChallengeProgress CP "
                    "       ON CP.UserChallengeID = UC.ID AND CP.ProgressDate = :today "
                    "WHERE UC.UserID = :uid"_s;
    QVariantMap bindings{{u"uid"_s, userId}, {u"today"_s, isoDate(today)}};

    if (!status.trimmed().isEmpty()) {
        sql += u" AND UC.CompletionStatus = :status"_s;
        bindings.insert(u"status"_s, status);
    }
    sql += u" ORDER BY UC.JoinedAt DESC"_s;
    return queryToList(sql, bindings, errorMessage);
}

QVariantMap Database::getUserChallengeById(int userId, int attemptId, QString *errorMessage)
{
    return queryToMap(UserChallengeSelect
                          + u" FROM UserChallenges UC "
                            "JOIN Challenges C ON C.ID = UC.ChallengeID "
                            "WHERE UC.UserID = :uid AND UC.ID = :attempt"_s,
                      {{u"uid"_s, userId}, {u"attempt"_s, attemptId}}, errorMessage);
}

bool Database::updateUserChallenge(int userId, int attemptId, double targetValue,
                                   int durationDays, QString *errorMessage)
{
    if (durationDays <= 0) {
        setError(errorMessage, u"Duration must be greater than zero."_s);
        return false;
    }

    QString error;
    const QVariantMap attempt = getUserChallengeById(userId, attemptId, &error);
    if (attempt.isEmpty()) {
        setErrorOr(errorMessage, error, u"Challenge attempt not found."_s);
        return false;
    }
    if (attempt.value(u"CompletionStatus"_s).toString() != "In Progress"_L1) {
        setError(errorMessage, u"Only active challenges can be edited."_s);
        return false;
    }

    const bool completion = attempt.value(u"GoalType"_s).toString() == "Completion"_L1;
    if (!completion && targetValue <= 0) {
        setError(errorMessage, u"A positive daily target is required."_s);
        return false;
    }

    return execute(u"UPDATE UserChallenges SET TargetValue = :target, DurationDays = :days "
                   "WHERE ID = :attempt AND UserID = :uid AND CompletionStatus = 'In Progress'"_s,
                   {{u"target"_s, completion ? QVariant() : QVariant(targetValue)},
                    {u"days"_s, durationDays},
                    {u"attempt"_s, attemptId},
                    {u"uid"_s, userId}},
                   errorMessage);
}

bool Database::abandonUserChallenge(int userId, int attemptId, QString *errorMessage)
{
    return execute(u"UPDATE UserChallenges SET CompletionStatus = 'Abandoned', CompletedAt = NULL "
                   "WHERE ID = :attempt AND UserID = :uid AND CompletionStatus = 'In Progress'"_s,
                   {{u"attempt"_s, attemptId}, {u"uid"_s, userId}}, errorMessage);
}

// ---- daily progress --------------------------------------------------------

QVariantMap Database::getDailyChallengeProgress(int userId, int attemptId, const QDate &date,
                                                QString *errorMessage)
{
    return queryToMap(ProgressSelect
                          + u" FROM ChallengeProgress CP "
                            "JOIN UserChallenges UC ON UC.ID = CP.UserChallengeID "
                            "WHERE UC.UserID = :uid AND UC.ID = :attempt "
                            "  AND CP.ProgressDate = :date"_s,
                      {{u"uid"_s, userId}, {u"attempt"_s, attemptId},
                       {u"date"_s, isoDate(date)}},
                      errorMessage);
}

QVariantList Database::getChallengeProgress(int userId, int attemptId, QString *errorMessage)
{
    return queryToList(ProgressSelect
                           + u" FROM ChallengeProgress CP "
                             "JOIN UserChallenges UC ON UC.ID = CP.UserChallengeID "
                             "WHERE UC.UserID = :uid AND UC.ID = :attempt "
                             "ORDER BY CP.ProgressDate DESC"_s,
                       {{u"uid"_s, userId}, {u"attempt"_s, attemptId}}, errorMessage);
}

bool Database::saveDailyChallengeProgress(int userId, int attemptId, const QDate &date,
                                          double value, const QString &notes,
                                          QString *errorMessage)
{
    if (value < 0) {
        setError(errorMessage, u"Progress cannot be negative."_s);
        return false;
    }

    QString error;
    const QVariantMap attempt = getUserChallengeById(userId, attemptId, &error);
    if (attempt.isEmpty()
        || attempt.value(u"CompletionStatus"_s).toString() != "In Progress"_L1) {
        setErrorOr(errorMessage, error, u"Active challenge was not found for this user."_s);
        return false;
    }

    const bool completion = attempt.value(u"GoalType"_s).toString() == "Completion"_L1;
    if (completion && value != 0.0 && value != 1.0) {
        setError(errorMessage, u"Completion progress must be 0 or 1."_s);
        return false;
    }

    return execute(
        u"INSERT INTO ChallengeProgress(UserChallengeID, ProgressDate, ProgressValue, Notes) "
        "VALUES(:attempt, :date, :value, :notes) "
        "ON CONFLICT(UserChallengeID, ProgressDate) DO UPDATE SET "
        "    ProgressValue = excluded.ProgressValue, Notes = excluded.Notes"_s,
        {{u"attempt"_s, attemptId}, {u"date"_s, isoDate(date)},
         {u"value"_s, value}, {u"notes"_s, nullIfEmpty(notes)}},
        errorMessage);
}

// ---- admin overview --------------------------------------------------------

QVariantMap Database::getAdminDashboardStatistics(QString *errorMessage)
{
    return queryToMap(
        u"SELECT "
        "  (SELECT COUNT(*) FROM Users)                                   AS TotalUsers, "
        "  (SELECT COUNT(*) FROM Users WHERE userRole = 'User')           AS RegularUsers, "
        "  (SELECT COUNT(*) FROM Challenges)                              AS TotalChallenges, "
        "  (SELECT COUNT(*) FROM Challenges WHERE IsActive = 1)           AS ActiveChallenges, "
        "  (SELECT COUNT(*) FROM UserChallenges)                          AS TotalChallengeAttempts, "
        "  (SELECT COUNT(*) FROM UserChallenges "
        "     WHERE CompletionStatus = 'In Progress')                     AS ActiveAttempts, "
        "  (SELECT COUNT(*) FROM UserChallenges "
        "     WHERE CompletionStatus = 'Completed')                       AS CompletedAttempts, "
        "  (SELECT COUNT(*) FROM UserChallenges "
        "     WHERE CompletionStatus = 'Abandoned')                       AS AbandonedAttempts, "
        "  (SELECT COUNT(*) FROM PrayerRecords "
        "     WHERE PrayerStatus = 'Completed')                           AS CompletedPrayerRecords, "
        "  (SELECT COUNT(*) FROM PrayerRecords "
        "     WHERE PrayerStatus = 'Missed')                              AS MissedPrayerRecords, "
        "  (SELECT COUNT(*) FROM PrayerRecords "
        "     WHERE PrayerStatus = 'Excused')                             AS ExcusedPrayerRecords"_s,
        {}, errorMessage);
}

QVariantList Database::getAllUsers(QString *errorMessage)
{
    return queryToList(u"SELECT Id, name, userRole, email, username, created_at "
                       "FROM Users ORDER BY created_at DESC"_s,
                       {}, errorMessage);
}

QVariantMap Database::getAdminPrayerStatistics(const QDate &from, const QDate &to,
                                               QString *errorMessage)
{
    return prayerStatistics(from, to, QVariant(), errorMessage);
}

QVariantList Database::getAdminChallengeStatistics(QString *errorMessage)
{
    return queryToList(
        u"SELECT C.ID AS ChallengeID, C.Title, C.GoalType, C.Unit, C.IsActive, "
        "       COUNT(UC.ID) AS TotalAttempts, "
        "       COALESCE(SUM(UC.CompletionStatus = 'In Progress'), 0) AS ActiveAttempts, "
        "       COALESCE(SUM(UC.CompletionStatus = 'Completed'), 0)   AS CompletedAttempts, "
        "       COALESCE(SUM(UC.CompletionStatus = 'Abandoned'), 0)   AS AbandonedAttempts "
        "FROM Challenges C LEFT JOIN UserChallenges UC ON UC.ChallengeID = C.ID "
        "GROUP BY C.ID "
        "ORDER BY TotalAttempts DESC, C.Title"_s,
        {}, errorMessage);
}
