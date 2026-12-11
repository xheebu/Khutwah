# Khutwah (خطوة)

A starter C++ desktop application using Qt Widgets and SQLite.

## Features in this first version

- Sign up with Name, Email, Username, Password, and Confirm Password.
- Log in with Username and Password.
- Unique username and email checks (case-insensitive).
- New accounts are saved locally in SQLite.
- Passwords are stored as PBKDF2-HMAC-SHA256 hashes with an individual random salt, not as plain text.
- Successful signup and login open an initially empty dashboard with only a Log Out button.
- Logging out returns to the login screen.

## Requirements

- Qt 6.2 or newer
- Qt modules: Widgets, Sql, and Network
- A C++17 compiler supported by your Qt kit
- CMake 3.21 or newer
- The Qt SQLite (QSQLITE) driver plugin

## Open and run with Qt Creator (recommended on Windows)

1. Install Qt using the official Qt online installer.
2. In the installer, select Qt 6, Qt Creator, and a desktop kit that includes its matching MinGW 64-bit compiler (or select the matching MSVC kit if you use Visual Studio).
3. Start Qt Creator.
4. Choose **File → Open File or Project** and select this folder's `CMakeLists.txt`.
5. Select the installed Desktop Qt kit when Qt Creator asks which kit to use.
6. Click **Configure Project**, then click the green **Run** button.

Use the compiler that belongs to the selected Qt kit. Do not mix a MinGW Qt kit with an unrelated compiler installation.

## Database location

The database is created automatically at Qt's writable application-data location, in a file named `khutwah.db`. It is not stored beside the executable. Deleting that file removes the locally registered accounts.

## Notes

This is a local/offline authentication demo for a desktop project, not a production identity system. Anyone with access to the Windows account may be able to access or copy the local database file. For a real service, authentication should be handled by a secure backend.
