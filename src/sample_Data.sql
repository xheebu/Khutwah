-- Khutwah SQLite demo data
-- Run AFTER khutwah_sqlite_schema.sql (or Database::initialize()).
-- All four demo accounts use the password: KhutwahDemo123!
-- Local development only: the included Admin account is a demo administrator.
PRAGMA foreign_keys = ON;
BEGIN TRANSACTION;

INSERT INTO Users (Id,name,userRole,email,username,salt,password_hash,created_at) VALUES (1, 'Ali Ahmed', 'User', 'ali@example.com', 'ali_ahmed', '57c486fa79b1a87bd29ee1328df1e06f', '361afe5cd13dcd74ce61a7835ff7a8b2595b6d69e4e1fd2a5fa09168d102faf5', '2026-11-01 10:00:00.0000000');
INSERT INTO Users (Id,name,userRole,email,username,salt,password_hash,created_at) VALUES (2, 'Sara Khan', 'User', 'sara@example.com', 'sara_khan', '9d5a8cc31152694086c0db19e98cf1a0', 'b95874d97899b2c3facc5c404b1d15ade555bf6aeb70c62f6daef9b3ef57cc84', '2026-11-02 11:30:00.0000000');
INSERT INTO Users (Id,name,userRole,email,username,salt,password_hash,created_at) VALUES (3, 'Usman Tariq', 'User', 'usman@example.com', 'usman_tariq', 'cdf3fa925fc8d7629c33fe4bd1311406', '2e51d52aa23c42ada7188bc47c281e00a8f1695e361712ad8be02257012d1c7c', '2026-11-03 09:15:00.0000000');
INSERT INTO Users (Id,name,userRole,email,username,salt,password_hash,created_at) VALUES (4, 'Admin User', 'Admin', 'admin@example.com', 'admin', '824117b1872dec001bc779a1b76fb86c', '8b441cae93e6750a8e5cce96649d8d92018f9e5b1ec85b838d18cb9ee4f7342f', '2026-10-25 08:00:00.0000000');

INSERT OR IGNORE INTO Prayers(ID,PrayerName) VALUES (3, 'Asr');
INSERT OR IGNORE INTO Prayers(ID,PrayerName) VALUES (2, 'Dhuhr');
INSERT OR IGNORE INTO Prayers(ID,PrayerName) VALUES (1, 'Fajr');
INSERT OR IGNORE INTO Prayers(ID,PrayerName) VALUES (5, 'Isha');
INSERT OR IGNORE INTO Prayers(ID,PrayerName) VALUES (4, 'Maghrib');

INSERT INTO Challenges(ID,Title,Description,GoalType,Unit,IsActive,CreatedAt) VALUES (1,'Read Quran','Develop a consistent Quran reading habit.','Quantity','Pages',1,'2026-11-01 00:00:00.0000000');
INSERT INTO Challenges(ID,Title,Description,GoalType,Unit,IsActive,CreatedAt) VALUES (2,'Quran Recitation','Spend time reciting the Holy Quran every day.','Duration','Minutes',1,'2026-11-02 00:00:00.0000000');
INSERT INTO Challenges(ID,Title,Description,GoalType,Unit,IsActive,CreatedAt) VALUES (3,'Daily Dhikr','Build a daily habit of remembering Allah.','Quantity','Count',1,'2026-11-03 00:00:00.0000000');
INSERT INTO Challenges(ID,Title,Description,GoalType,Unit,IsActive,CreatedAt) VALUES (4,'Prayer Consistency','Maintain consistency in daily prayers.','Completion',NULL,1,'2026-11-04 00:00:00.0000000');
INSERT INTO Challenges(ID,Title,Description,GoalType,Unit,IsActive,CreatedAt) VALUES (5,'Read Quran Translation','Develop a habit of reading Quran translation.','Quantity','Pages',0,'2026-11-05 00:00:00.0000000');

INSERT INTO UserChallenges(ID,UserID,ChallengeID,TargetValue,DurationDays,JoinedAt,CompletionStatus,CompletedAt) VALUES (1,1,1,15.00,30,'2026-12-01 00:00:00.0000000','In Progress',NULL);
INSERT INTO UserChallenges(ID,UserID,ChallengeID,TargetValue,DurationDays,JoinedAt,CompletionStatus,CompletedAt) VALUES (2,2,1,5.00,7,'2026-12-01 00:00:00.0000000','Completed','2026-12-08 00:00:00.0000000');
INSERT INTO UserChallenges(ID,UserID,ChallengeID,TargetValue,DurationDays,JoinedAt,CompletionStatus,CompletedAt) VALUES (3,3,2,30.00,14,'2026-12-10 00:00:00.0000000','In Progress',NULL);
INSERT INTO UserChallenges(ID,UserID,ChallengeID,TargetValue,DurationDays,JoinedAt,CompletionStatus,CompletedAt) VALUES (4,1,3,100.00,21,'2026-11-20 00:00:00.0000000','Abandoned',NULL);
INSERT INTO UserChallenges(ID,UserID,ChallengeID,TargetValue,DurationDays,JoinedAt,CompletionStatus,CompletedAt) VALUES (5,2,4,NULL,30,'2026-12-05 00:00:00.0000000','In Progress',NULL);
INSERT INTO UserChallenges(ID,UserID,ChallengeID,TargetValue,DurationDays,JoinedAt,CompletionStatus,CompletedAt) VALUES (6,1,2,20.00,7,'2026-12-12 00:00:00.0000000','In Progress',NULL);

INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (1,1,'2026-12-01',12.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (2,1,'2026-12-02',15.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (3,1,'2026-12-03',10.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (4,1,'2026-12-14',15.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (5,1,'2026-12-15',8.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (6,2,'2026-12-01',5.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (7,2,'2026-12-02',6.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (8,2,'2026-12-03',5.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (9,2,'2026-12-04',5.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (10,2,'2026-12-05',7.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (11,2,'2026-12-06',5.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (12,2,'2026-12-07',5.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (13,3,'2026-12-10',25.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (14,3,'2026-12-11',30.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (15,3,'2026-12-12',20.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (16,3,'2026-12-13',35.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (17,3,'2026-12-14',30.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (18,4,'2026-11-20',100.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (19,4,'2026-11-21',80.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (20,4,'2026-11-22',100.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (21,5,'2026-12-05',1.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (22,5,'2026-12-06',1.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (23,5,'2026-12-07',0.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (24,5,'2026-12-08',1.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (25,6,'2026-12-12',15.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (26,6,'2026-12-13',20.00,NULL);
INSERT INTO ChallengeProgress(ID,UserChallengeID,ProgressDate,ProgressValue,Notes) VALUES (27,6,'2026-12-14',18.00,NULL);

INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (1,1,1,'2026-12-15','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (2,1,2,'2026-12-15','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (3,1,3,'2026-12-15','Missed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (4,1,1,'2026-12-14','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (5,1,2,'2026-12-14','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (6,1,3,'2026-12-14','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (7,1,4,'2026-12-14','Missed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (8,1,5,'2026-12-14','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (9,2,1,'2026-12-15','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (10,2,2,'2026-12-15','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (11,2,3,'2026-12-15','Excused',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (12,3,1,'2026-12-15','Completed',NULL,NULL);
INSERT INTO PrayerRecords(ID,UserID,PrayerID,PrayerDate,PrayerStatus,PrayerTime,Notes) VALUES (13,3,2,'2026-12-15','Missed',NULL,NULL);

COMMIT;
