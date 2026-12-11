#include "authwindow.h"
#include "database.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {
QLabel *makeLabel(const QString &text, QWidget *parent = nullptr)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("fieldLabel"));
    return label;
}

QLineEdit *makeField(const QString &placeholder,
                     QLineEdit::EchoMode echoMode = QLineEdit::Normal,
                     QWidget *parent = nullptr)
{
    auto *field = new QLineEdit(parent);
    field->setPlaceholderText(placeholder);
    field->setEchoMode(echoMode);
    field->setMinimumHeight(46);
    return field;
}

void addField(QVBoxLayout *layout, const QString &labelText, QLineEdit *field)
{
    layout->addWidget(makeLabel(labelText));
    layout->addWidget(field);
    layout->addSpacing(10);
}

QFrame *makeCard(QWidget *parent = nullptr)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("authCard"));
    card->setMaximumWidth(460);
    return card;
}

QLabel *makeBrandTitle(QWidget *parent = nullptr)
{
    auto *title = new QLabel(QStringLiteral("Khutwah"), parent);
    title->setObjectName(QStringLiteral("brandTitle"));
    title->setAlignment(Qt::AlignCenter);
    return title;
}

QLabel *makeSubtitle(const QString &text, QWidget *parent = nullptr)
{
    auto *subtitle = new QLabel(text, parent);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    subtitle->setAlignment(Qt::AlignCenter);
    return subtitle;
}
}

AuthWindow::AuthWindow(Database *database, QWidget *parent)
    : QWidget(parent),
      m_database(database),
      m_pages(new QStackedWidget(this)),
      m_loginUsername(nullptr),
      m_loginPassword(nullptr),
      m_signupName(nullptr),
      m_signupEmail(nullptr),
      m_signupUsername(nullptr),
      m_signupPassword(nullptr),
      m_signupConfirmPassword(nullptr)
{
    setWindowTitle(QStringLiteral("Khutwah"));
    setMinimumSize(720, 650);
    resize(960, 760);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 24);
    rootLayout->addWidget(m_pages);

    m_pages->addWidget(createLoginPage());
    m_pages->addWidget(createSignupPage());
    m_pages->addWidget(createDashboardPage());
    m_pages->setCurrentIndex(0);

    setStyleSheet(QStringLiteral(R"(
        QWidget {
            background-color: #0b1220;
            color: #e5e7eb;
            font-family: "Segoe UI";
            font-size: 14px;
        }
        QFrame#authCard {
            background-color: #111c2e;
            border: 1px solid #26364d;
            border-radius: 18px;
        }
        QLabel#brandTitle {
            color: #f8fafc;
            font-size: 34px;
            font-weight: 700;
            letter-spacing: 1px;
        }
        QLabel#subtitle {
            color: #94a3b8;
            font-size: 14px;
        }
        QLabel#fieldLabel {
            color: #cbd5e1;
            font-size: 13px;
            font-weight: 600;
            background: transparent;
        }
        QLineEdit {
            background-color: #0b1526;
            color: #f8fafc;
            border: 1px solid #334155;
            border-radius: 9px;
            padding: 0 13px;
            selection-background-color: #2563eb;
        }
        QLineEdit:focus {
            border: 1px solid #60a5fa;
        }
        QLineEdit::placeholder {
            color: #64748b;
        }
        QPushButton {
            min-height: 44px;
            border-radius: 9px;
            padding: 0 16px;
            font-weight: 600;
        }
        QPushButton#primaryButton {
            background-color: #2563eb;
            color: white;
            border: none;
        }
        QPushButton#primaryButton:hover {
            background-color: #1d4ed8;
        }
        QPushButton#primaryButton:pressed {
            background-color: #1e40af;
        }
        QPushButton#linkButton {
            background: transparent;
            color: #60a5fa;
            border: none;
            min-height: 30px;
            padding: 2px;
        }
        QPushButton#linkButton:hover {
            color: #93c5fd;
        }
        QPushButton#logoutButton {
            background-color: #7f1d1d;
            color: #fee2e2;
            border: 1px solid #991b1b;
            min-width: 110px;
        }
        QPushButton#logoutButton:hover {
            background-color: #991b1b;
        }
    )"));
}

QWidget *AuthWindow::createLoginPage()
{
    auto *page = new QWidget;
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(12, 12, 12, 12);
    pageLayout->addStretch();

    auto *card = makeCard(page);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(38, 34, 38, 30);
    cardLayout->setSpacing(5);

    cardLayout->addWidget(makeBrandTitle(card));
    cardLayout->addWidget(makeSubtitle(QStringLiteral("Your next step starts here."), card));
    cardLayout->addSpacing(28);

    m_loginUsername = makeField(QStringLiteral("Enter your username"), QLineEdit::Normal, card);
    m_loginPassword = makeField(QStringLiteral("Enter your password"), QLineEdit::Password, card);
    addField(cardLayout, QStringLiteral("Username"), m_loginUsername);
    addField(cardLayout, QStringLiteral("Password"), m_loginPassword);

    auto *loginButton = new QPushButton(QStringLiteral("Log In"), card);
    loginButton->setObjectName(QStringLiteral("primaryButton"));
    cardLayout->addSpacing(8);
    cardLayout->addWidget(loginButton);

    auto *switchRow = new QHBoxLayout;
    auto *switchText = new QLabel(QStringLiteral("Don't have an account?"), card);
    switchText->setStyleSheet(QStringLiteral("color: #94a3b8; background: transparent;"));
    auto *signupButton = new QPushButton(QStringLiteral("Create account"), card);
    signupButton->setObjectName(QStringLiteral("linkButton"));
    switchRow->addStretch();
    switchRow->addWidget(switchText);
    switchRow->addWidget(signupButton);
    switchRow->addStretch();
    cardLayout->addSpacing(12);
    cardLayout->addLayout(switchRow);

    connect(loginButton, &QPushButton::clicked, this, [this]() { handleLogin(); });
    connect(m_loginPassword, &QLineEdit::returnPressed, this, [this]() { handleLogin(); });
    connect(signupButton, &QPushButton::clicked, this, [this]() {
        m_pages->setCurrentIndex(1);
    });

    pageLayout->addWidget(card, 0, Qt::AlignHCenter);
    pageLayout->addStretch();
    return page;
}

QWidget *AuthWindow::createSignupPage()
{
    auto *page = new QWidget;
    auto *pageLayout = new QVBoxLayout(page);
    pageLayout->setContentsMargins(12, 8, 12, 8);
    pageLayout->addStretch();

    auto *card = makeCard(page);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(38, 24, 38, 22);
    cardLayout->setSpacing(2);

    cardLayout->addWidget(makeBrandTitle(card));
    cardLayout->addWidget(makeSubtitle(QStringLiteral("Create your Khutwah account."), card));
    cardLayout->addSpacing(14);

    m_signupName = makeField(QStringLiteral("Enter your full name"), QLineEdit::Normal, card);
    m_signupEmail = makeField(QStringLiteral("Enter your email address"), QLineEdit::Normal, card);
    m_signupUsername = makeField(QStringLiteral("Choose a username"), QLineEdit::Normal, card);
    m_signupPassword = makeField(QStringLiteral("Create a password"), QLineEdit::Password, card);
    m_signupConfirmPassword = makeField(QStringLiteral("Enter your password again"), QLineEdit::Password, card);

    addField(cardLayout, QStringLiteral("Name"), m_signupName);
    addField(cardLayout, QStringLiteral("Email"), m_signupEmail);
    addField(cardLayout, QStringLiteral("Username"), m_signupUsername);
    addField(cardLayout, QStringLiteral("Password"), m_signupPassword);
    addField(cardLayout, QStringLiteral("Confirm Password"), m_signupConfirmPassword);

    auto *signupButton = new QPushButton(QStringLiteral("Create Account"), card);
    signupButton->setObjectName(QStringLiteral("primaryButton"));
    cardLayout->addSpacing(2);
    cardLayout->addWidget(signupButton);

    auto *switchRow = new QHBoxLayout;
    auto *switchText = new QLabel(QStringLiteral("Already have an account?"), card);
    switchText->setStyleSheet(QStringLiteral("color: #94a3b8; background: transparent;"));
    auto *loginButton = new QPushButton(QStringLiteral("Log in"), card);
    loginButton->setObjectName(QStringLiteral("linkButton"));
    switchRow->addStretch();
    switchRow->addWidget(switchText);
    switchRow->addWidget(loginButton);
    switchRow->addStretch();
    cardLayout->addSpacing(4);
    cardLayout->addLayout(switchRow);

    connect(signupButton, &QPushButton::clicked, this, [this]() { handleSignup(); });
    connect(m_signupConfirmPassword, &QLineEdit::returnPressed, this, [this]() { handleSignup(); });
    connect(loginButton, &QPushButton::clicked, this, [this]() {
        m_pages->setCurrentIndex(0);
    });

    pageLayout->addWidget(card, 0, Qt::AlignHCenter);
    pageLayout->addStretch();
    return page;
}

QWidget *AuthWindow::createDashboardPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *topRow = new QHBoxLayout;
    topRow->addStretch();

    auto *logoutButton = new QPushButton(QStringLiteral("Log Out"), page);
    logoutButton->setObjectName(QStringLiteral("logoutButton"));
    topRow->addWidget(logoutButton);
    layout->addLayout(topRow);
    layout->addStretch();

    connect(logoutButton, &QPushButton::clicked, this, [this]() { showLogin(); });
    return page;
}

void AuthWindow::handleLogin()
{
    const QString username = m_loginUsername->text().trimmed();
    const QString password = m_loginPassword->text();

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Missing information"),
                             QStringLiteral("Enter your username and password."));
        return;
    }

    QString registeredName;
    QString errorMessage;
    if (!m_database->authenticateUser(username, password, &registeredName, &errorMessage)) {
        QMessageBox::warning(this, QStringLiteral("Login failed"), errorMessage);
        return;
    }

    m_loginPassword->clear();
    showDashboard();
}

void AuthWindow::handleSignup()
{
    const QString name = m_signupName->text().trimmed();
    const QString email = m_signupEmail->text().trimmed();
    const QString username = m_signupUsername->text().trimmed();
    const QString password = m_signupPassword->text();
    const QString confirmPassword = m_signupConfirmPassword->text();

    if (name.isEmpty() || email.isEmpty() || username.isEmpty()
        || password.isEmpty() || confirmPassword.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Missing information"),
                             QStringLiteral("Please complete every field."));
        return;
    }

    static const QRegularExpression emailPattern(
        QStringLiteral(R"(^[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}$)"),
        QRegularExpression::CaseInsensitiveOption);
    if (!emailPattern.match(email).hasMatch()) {
        QMessageBox::warning(this, QStringLiteral("Invalid email"),
                             QStringLiteral("Enter a valid email address."));
        return;
    }

    if (username.contains(QRegularExpression(QStringLiteral("\\s")))) {
        QMessageBox::warning(this, QStringLiteral("Invalid username"),
                             QStringLiteral("Username cannot contain spaces."));
        return;
    }

    if (password.length() < 8) {
        QMessageBox::warning(this, QStringLiteral("Weak password"),
                             QStringLiteral("Use a password with at least 8 characters."));
        return;
    }

    if (password != confirmPassword) {
        QMessageBox::warning(this, QStringLiteral("Password mismatch"),
                             QStringLiteral("Password and Confirm Password do not match."));
        return;
    }

    QString errorMessage;
    if (!m_database->registerUser(name, email, username, password, &errorMessage)) {
        QMessageBox::warning(this, QStringLiteral("Signup failed"), errorMessage);
        return;
    }

    m_signupPassword->clear();
    m_signupConfirmPassword->clear();
    QMessageBox::information(this, QStringLiteral("Account created"),
                             QStringLiteral("Your account has been created successfully."));
    showDashboard();
}

void AuthWindow::showDashboard()
{
    m_pages->setCurrentIndex(2);
}

void AuthWindow::showLogin()
{
    m_loginUsername->clear();
    m_loginPassword->clear();
    m_pages->setCurrentIndex(0);
}
