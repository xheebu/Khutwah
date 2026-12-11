#ifndef AUTHWINDOW_H
#define AUTHWINDOW_H

#include <QWidget>

class Database;
class QLineEdit;
class QStackedWidget;

class AuthWindow : public QWidget
{
public:
    explicit AuthWindow(Database *database, QWidget *parent = nullptr);

private:
    Database *m_database;
    QStackedWidget *m_pages;

    QLineEdit *m_loginUsername;
    QLineEdit *m_loginPassword;

    QLineEdit *m_signupName;
    QLineEdit *m_signupEmail;
    QLineEdit *m_signupUsername;
    QLineEdit *m_signupPassword;
    QLineEdit *m_signupConfirmPassword;

    QWidget *createLoginPage();
    QWidget *createSignupPage();
    QWidget *createDashboardPage();

    void handleLogin();
    void handleSignup();
    void showDashboard();
    void showLogin();
};

#endif // AUTHWINDOW_H
