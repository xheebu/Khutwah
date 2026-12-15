#include "authwindow.h"
#include "database.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPalette>
#include <QPushButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

const QString StyleSheet = uR"css(
    QWidget {
        background-color: #0b1220;
        color: #e5e7eb;
        font-family: "Segoe UI";
        font-size: 14px;
    }
    QLabel {
        background: transparent;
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
    QLabel#subtitle, QLabel#mutedLabel {
        color: #94a3b8;
    }
    QLabel#fieldLabel {
        color: #cbd5e1;
        font-size: 13px;
        font-weight: 600;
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
    QPushButton#primaryButton:hover   { background-color: #1d4ed8; }
    QPushButton#primaryButton:pressed { background-color: #1e40af; }
    QPushButton#linkButton {
        background: transparent;
        color: #60a5fa;
        border: none;
        min-height: 30px;
        padding: 2px;
    }
    QPushButton#linkButton:hover { color: #93c5fd; }
    QPushButton#logoutButton {
        background-color: #7f1d1d;
        color: #fee2e2;
        border: 1px solid #991b1b;
        min-width: 110px;
    }
    QPushButton#logoutButton:hover { background-color: #991b1b; }
)css"_s;

QLabel *makeLabel(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(objectName);
    return label;
}

QLineEdit *makeField(const QString &placeholder, QLineEdit::EchoMode echoMode, QWidget *parent)
{
    auto *field = new QLineEdit(parent);
    field->setPlaceholderText(placeholder);
    field->setEchoMode(echoMode);
    field->setMinimumHeight(46);

    QPalette palette = field->palette();
    palette.setColor(QPalette::PlaceholderText, QColor(0x64, 0x74, 0x8b));
    field->setPalette(palette);
    return field;
}

QPushButton *makeButton(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(objectName);
    return button;
}

void addField(QVBoxLayout *layout, const QString &labelText, QLineEdit *field)
{
    layout->addWidget(makeLabel(labelText, u"fieldLabel"_s, field->parentWidget()));
    layout->addWidget(field);
    layout->addSpacing(10);
}

// A rounded card with the brand title and a subtitle already added.
QFrame *makeCard(const QString &subtitle, QVBoxLayout *&cardLayout, const QMargins &margins,
                 int spacing)
{
    auto *card = new QFrame;
    card->setObjectName(u"authCard"_s);
    card->setMaximumWidth(460);

    cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(margins);
    cardLayout->setSpacing(spacing);

    auto *title = makeLabel(u"Khutwah"_s, u"brandTitle"_s, card);
    title->setAlignment(Qt::AlignCenter);
    auto *sub = makeLabel(subtitle, u"subtitle"_s, card);
    sub->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(title);
    cardLayout->addWidget(sub);
    return card;
}

// "Don't have an account?  [Create account]"
void addSwitchRow(QVBoxLayout *cardLayout, const QString &prompt, QPushButton *button)
{
    auto *row = new QHBoxLayout;
    row->addStretch();
    row->addWidget(makeLabel(prompt, u"mutedLabel"_s, button->parentWidget()));
    row->addWidget(button);
    row->addStretch();
    cardLayout->addLayout(row);
}

QWidget *centerInPage(QFrame *card, int verticalMargin)
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, verticalMargin, 12, verticalMargin);
    layout->addStretch();
    layout->addWidget(card, 0, Qt::AlignHCenter);
    layout->addStretch();
    return page;
}

bool isValidEmail(const QString &email)
{
    static const QRegularExpression pattern(uR"(^[A-Z0-9._%+-]+@[A-Z0-9.-]+\.[A-Z]{2,}$)"_s,
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern.match(email).hasMatch();
}

bool containsWhitespace(const QString &text)
{
    return std::any_of(text.cbegin(), text.cend(), [](QChar c) { return c.isSpace(); });
}

} // namespace

AuthWindow::AuthWindow(Database *database, QWidget *parent)
    : QWidget(parent),
      m_database(database),
      m_pages(new QStackedWidget(this))
{
    setWindowTitle(u"Khutwah"_s);
    setMinimumSize(720, 650);
    resize(960, 760);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 24);
    rootLayout->addWidget(m_pages);

    // Order must match the Page enum.
    m_pages->addWidget(createLoginPage());
    m_pages->addWidget(createSignupPage());
    m_pages->addWidget(createDashboardPage());
    m_pages->setCurrentIndex(LoginPage);

    setStyleSheet(StyleSheet);
}

QWidget *AuthWindow::createLoginPage()
{
    QVBoxLayout *cardLayout = nullptr;
    QFrame *card = makeCard(u"Your next step starts here."_s, cardLayout,
                            QMargins(38, 34, 38, 30), 5);
    cardLayout->addSpacing(28);

    m_loginUsername = makeField(u"Enter your username or email"_s, QLineEdit::Normal, card);
    m_loginPassword = makeField(u"Enter your password"_s, QLineEdit::Password, card);
    addField(cardLayout, u"Username or email"_s, m_loginUsername);
    addField(cardLayout, u"Password"_s, m_loginPassword);

    auto *loginButton = makeButton(u"Log In"_s, u"primaryButton"_s, card);
    cardLayout->addSpacing(8);
    cardLayout->addWidget(loginButton);

    auto *signupButton = makeButton(u"Create account"_s, u"linkButton"_s, card);
    cardLayout->addSpacing(12);
    addSwitchRow(cardLayout, u"Don't have an account?"_s, signupButton);

    connect(loginButton, &QPushButton::clicked, this, &AuthWindow::handleLogin);
    connect(m_loginPassword, &QLineEdit::returnPressed, this, &AuthWindow::handleLogin);
    connect(signupButton, &QPushButton::clicked, this,
            [this] { m_pages->setCurrentIndex(SignupPage); });

    return centerInPage(card, 12);
}

QWidget *AuthWindow::createSignupPage()
{
    QVBoxLayout *cardLayout = nullptr;
    QFrame *card = makeCard(u"Create your Khutwah account."_s, cardLayout,
                            QMargins(38, 24, 38, 22), 2);
    cardLayout->addSpacing(14);

    m_signupName = makeField(u"Enter your full name"_s, QLineEdit::Normal, card);
    m_signupEmail = makeField(u"Enter your email address"_s, QLineEdit::Normal, card);
    m_signupUsername = makeField(u"Choose a username"_s, QLineEdit::Normal, card);
    m_signupPassword = makeField(u"Create a password"_s, QLineEdit::Password, card);
    m_signupConfirmPassword = makeField(u"Enter your password again"_s, QLineEdit::Password, card);

    addField(cardLayout, u"Name"_s, m_signupName);
    addField(cardLayout, u"Email"_s, m_signupEmail);
    addField(cardLayout, u"Username"_s, m_signupUsername);
    addField(cardLayout, u"Password"_s, m_signupPassword);
    addField(cardLayout, u"Confirm Password"_s, m_signupConfirmPassword);

    auto *signupButton = makeButton(u"Create Account"_s, u"primaryButton"_s, card);
    cardLayout->addSpacing(2);
    cardLayout->addWidget(signupButton);

    auto *loginButton = makeButton(u"Log in"_s, u"linkButton"_s, card);
    cardLayout->addSpacing(4);
    addSwitchRow(cardLayout, u"Already have an account?"_s, loginButton);

    connect(signupButton, &QPushButton::clicked, this, &AuthWindow::handleSignup);
    connect(m_signupConfirmPassword, &QLineEdit::returnPressed, this, &AuthWindow::handleSignup);
    connect(loginButton, &QPushButton::clicked, this,
            [this] { m_pages->setCurrentIndex(LoginPage); });

    return centerInPage(card, 8);
}

QWidget *AuthWindow::createDashboardPage()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *logoutButton = makeButton(u"Log Out"_s, u"logoutButton"_s, page);
    auto *topRow = new QHBoxLayout;
    topRow->addStretch();
    topRow->addWidget(logoutButton);
    layout->addLayout(topRow);
    layout->addStretch();

    connect(logoutButton, &QPushButton::clicked, this, &AuthWindow::showLogin);
    return page;
}

void AuthWindow::handleLogin()
{
    const QString username = m_loginUsername->text().trimmed();
    const QString password = m_loginPassword->text();

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, u"Missing information"_s,
                             u"Enter your username and password."_s);
        return;
    }

    QString error;
    if (!m_database->authenticateUser(username, password, nullptr, &error)) {
        QMessageBox::warning(this, u"Login failed"_s, error);
        return;
    }

    m_loginPassword->clear();
    m_pages->setCurrentIndex(DashboardPage);
}

void AuthWindow::handleSignup()
{
    const QString name = m_signupName->text().trimmed();
    const QString email = m_signupEmail->text().trimmed();
    const QString username = m_signupUsername->text().trimmed();
    const QString password = m_signupPassword->text();
    const QString confirmPassword = m_signupConfirmPassword->text();

    const auto reject = [this](const QString &title, const QString &message) {
        QMessageBox::warning(this, title, message);
    };

    if (name.isEmpty() || email.isEmpty() || username.isEmpty()
        || password.isEmpty() || confirmPassword.isEmpty())
        return reject(u"Missing information"_s, u"Please complete every field."_s);

    if (!isValidEmail(email))
        return reject(u"Invalid email"_s, u"Enter a valid email address."_s);

    if (containsWhitespace(username))
        return reject(u"Invalid username"_s, u"Username cannot contain spaces."_s);

    if (password.size() < Database::MinPasswordLength)
        return reject(u"Weak password"_s,
                      u"Use a password with at least %1 characters."_s
                          .arg(Database::MinPasswordLength));

    if (password != confirmPassword)
        return reject(u"Password mismatch"_s,
                      u"Password and Confirm Password do not match."_s);

    QString error;
    if (!m_database->registerUser(name, email, username, password, &error))
        return reject(u"Signup failed"_s, error);

    m_signupPassword->clear();
    m_signupConfirmPassword->clear();
    QMessageBox::information(this, u"Account created"_s,
                             u"Your account has been created successfully."_s);
    m_pages->setCurrentIndex(DashboardPage);
}

void AuthWindow::showLogin()
{
    m_loginUsername->clear();
    m_loginPassword->clear();
    m_pages->setCurrentIndex(LoginPage);
}
