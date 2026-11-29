/*
 * iBoard licensing - Mirotech Solutions
 *
 * Annual licence with a 14-day demo. Offline activation code bound to the
 * institution name and an expiry date (HMAC-SHA256, key injected at build time).
 * When the demo or licence has expired iBoard keeps working in "basic mode":
 * the board works, Mirotech content (widgets marked with an "iboard.pro" file)
 * is hidden from the library.
 *
 * This file is part of iBoard, a modified version of OpenBoard (GPLv3).
 */

#ifndef UBLICENSE_H
#define UBLICENSE_H

#include <QObject>
#include <QDate>
#include <QString>

class QWidget;

class UBLicense : public QObject
{
    Q_OBJECT

public:
    enum State { Licensed, Demo, DemoExpired, Expired };

    static UBLicense* instance();

    State state() const { return mState; }
    int daysLeft() const { return mDaysLeft; }
    QString institution() const { return mInstitution; }
    QDate expiry() const { return mExpiry; }

    // true while the licence or demo is valid - used by the library scan (thread safe read)
    static bool proContentAllowed();

    // returns true and stores the licence if the code is valid for this name
    bool activate(const QString& institution, const QString& code, QString* error = nullptr);

    QString statusText() const;

    static int demoDays() { return 14; }

public slots:
    void startupCheck(QWidget* parent);
    void showDialog(QWidget* parent = nullptr);

private:
    UBLicense();
    void evaluate();
    static bool verify(const QString& institution, const QString& code, QDate* expiry);
    static QString normalizeName(const QString& name);

    State mState;
    int mDaysLeft;
    QString mInstitution;
    QDate mExpiry;
    static bool sProAllowed;
};

#endif // UBLICENSE_H
