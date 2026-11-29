/*
 * iBoard licensing - Mirotech Solutions
 * This file is part of iBoard, a modified version of OpenBoard (GPLv3).
 */

#include "UBLicense.h"

#include <QSettings>
#include <QMessageAuthenticationCode>
#include <QCryptographicHash>
#include <QDialog>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QMessageBox>
#include <QApplication>
#include <cstring>

// The signing key is generated at build time from a GitHub Actions secret
// (see .github/workflows/build-windows.yml). It is never stored in the repository.
#if defined(__has_include)
#  if __has_include("UBLicenseKey.h")
#    include "UBLicenseKey.h"
#  endif
#endif
#ifndef IBOARD_LICENSE_KEY
#  define IBOARD_LICENSE_KEY "iboard-development-key-not-for-release"
#endif

static const char* kOrg = "Mirotech";
static const char* kApp = "iBoard";
static const QDate kEpoch(2020, 1, 1);
static const char* kB32 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";

bool UBLicense::sProAllowed = true;

static QString tr8(const char* s) { return QString::fromUtf8(s); }

UBLicense* UBLicense::instance()
{
    static UBLicense* s = nullptr;
    if (!s)
        s = new UBLicense();
    return s;
}

UBLicense::UBLicense()
    : QObject(qApp)
    , mState(Demo)
    , mDaysLeft(demoDays())
{
    evaluate();
}

bool UBLicense::proContentAllowed()
{
    return sProAllowed;
}

QString UBLicense::normalizeName(const QString& name)
{
    return name.simplified();
}

static QByteArray base32Decode(const QString& in)
{
    QString s = in.toUpper();
    s.remove('-'); s.remove(' ');
    s.replace('0', 'O'); s.replace('1', 'I'); s.replace('8', 'B');
    QByteArray out;
    quint32 buffer = 0;
    int bits = 0;
    for (QChar c : s) {
        const char* p = strchr(kB32, c.toLatin1());
        if (!p || c.toLatin1() == 0)
            return QByteArray();
        buffer = (buffer << 5) | quint32(p - kB32);
        bits += 5;
        if (bits >= 8) {
            out.append(char((buffer >> (bits - 8)) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

bool UBLicense::verify(const QString& institution, const QString& code, QDate* expiry)
{
    QByteArray raw = base32Decode(code);
    if (raw.size() < 12)
        return false;

    int days = (quint8(raw[0]) << 8) | quint8(raw[1]);
    int flags = quint8(raw[2]);
    QByteArray mac = raw.mid(3, 9);

    QByteArray msg = "IBOARD1|" + normalizeName(institution).toUtf8() + "|" + QByteArray::number(days) + "|" + QByteArray::number(flags);
    QByteArray full = QMessageAuthenticationCode::hash(msg, QByteArray(IBOARD_LICENSE_KEY), QCryptographicHash::Sha256);
    if (full.left(9) != mac)
        return false;

    if (expiry)
        *expiry = kEpoch.addDays(days);
    return true;
}

void UBLicense::evaluate()
{
    QSettings s(kOrg, kApp);
    QDate today = QDate::currentDate();

    // protection against turning the clock back
    QDate lastSeen = QDate::fromString(s.value("ls").toString(), Qt::ISODate);
    if (lastSeen.isValid() && today < lastSeen.addDays(-1))
        today = lastSeen;
    if (!lastSeen.isValid() || today > lastSeen)
        s.setValue("ls", today.toString(Qt::ISODate));

    QDate firstRun = QDate::fromString(s.value("fr").toString(), Qt::ISODate);
    if (!firstRun.isValid()) {
        firstRun = today;
        s.setValue("fr", firstRun.toString(Qt::ISODate));
    }

    mInstitution = s.value("name").toString();
    QString code = s.value("code").toString();
    QDate exp;

    if (!code.isEmpty() && verify(mInstitution, code, &exp)) {
        mExpiry = exp;
        mDaysLeft = today.daysTo(exp);
        mState = mDaysLeft >= 0 ? Licensed : Expired;
    } else {
        int used = firstRun.daysTo(today);
        mDaysLeft = demoDays() - used;
        mState = mDaysLeft > 0 ? Demo : DemoExpired;
    }

    sProAllowed = (mState == Licensed || mState == Demo);
}

bool UBLicense::activate(const QString& institution, const QString& code, QString* error)
{
    QDate exp;
    if (normalizeName(institution).isEmpty()) {
        if (error) *error = tr8("יש להזין את שם המוסד בדיוק כפי שנמסר יחד עם הקוד.");
        return false;
    }
    if (!verify(institution, code, &exp)) {
        if (error) *error = tr8("קוד ההפעלה אינו תואם לשם המוסד. בדקו את השם והקוד ונסו שוב.");
        return false;
    }
    if (exp < QDate::currentDate()) {
        if (error) *error = tr8("תוקף הקוד הזה כבר הסתיים. לחידוש פנו למירוטק פתרונות.");
        return false;
    }
    QSettings s(kOrg, kApp);
    s.setValue("name", normalizeName(institution));
    s.setValue("code", code.trimmed().toUpper());
    evaluate();
    return true;
}

QString UBLicense::statusText() const
{
    switch (mState) {
    case Licensed:
        return tr8("מורשה ל: %1\nבתוקף עד: %2 (עוד %3 ימים)")
            .arg(mInstitution, mExpiry.toString("dd/MM/yyyy")).arg(mDaysLeft);
    case Demo:
        return tr8("גרסת ניסיון – נותרו %1 ימים").arg(mDaysLeft);
    case DemoExpired:
        return tr8("תקופת הניסיון הסתיימה.\niBoard עובד במצב בסיסי – התוכן הייחודי (תנ״ך, משניות, גמרא ומשחקים) נעול.");
    case Expired:
        return tr8("תוקף הרישיון של %1 הסתיים ב-%2.\niBoard עובד במצב בסיסי – התוכן הייחודי נעול.")
            .arg(mInstitution, mExpiry.toString("dd/MM/yyyy"));
    }
    return QString();
}

void UBLicense::startupCheck(QWidget* parent)
{
    QString title, text;
    bool remind = false;

    if (mState == Demo) {
        title = tr8("iBoard – גרסת ניסיון");
        text = statusText();
        remind = true;
    } else if (mState == DemoExpired || mState == Expired) {
        title = tr8("iBoard – נדרש רישיון");
        text = statusText();
        remind = true;
    } else if (mState == Licensed && mDaysLeft <= 30) {
        QSettings s(kOrg, kApp);
        QString todayStr = QDate::currentDate().toString(Qt::ISODate);
        if (s.value("lastReminder").toString() != todayStr) {
            s.setValue("lastReminder", todayStr);
            title = tr8("iBoard – תזכורת לחידוש רישיון");
            text = tr8("הרישיון של %1 יסתיים בעוד %2 ימים (%3).")
                       .arg(mInstitution).arg(mDaysLeft).arg(mExpiry.toString("dd/MM/yyyy"));
            remind = true;
        }
    }

    if (!remind)
        return;

    QMessageBox box(parent);
    box.setLayoutDirection(Qt::RightToLeft);
    box.setWindowTitle(title);
    box.setIcon(mState == Demo || mState == Licensed ? QMessageBox::Information : QMessageBox::Warning);
    box.setText(text + tr8("\n\nלרכישה וחידוש: מירוטק פתרונות 055-972-2233"));
    QPushButton* act = box.addButton(tr8("הפעלת רישיון"), QMessageBox::AcceptRole);
    box.addButton(tr8("המשך"), QMessageBox::RejectRole);
    box.exec();
    if (box.clickedButton() == act)
        showDialog(parent);
}

void UBLicense::showDialog(QWidget* parent)
{
    QDialog dlg(parent);
    dlg.setLayoutDirection(Qt::RightToLeft);
    dlg.setWindowTitle(tr8("רישיון iBoard"));
    dlg.setMinimumWidth(460);

    QVBoxLayout* v = new QVBoxLayout(&dlg);
    QLabel* status = new QLabel(statusText());
    status->setWordWrap(true);
    status->setStyleSheet("font-size: 13px; font-weight: bold; padding: 6px;");
    v->addWidget(status);

    QFormLayout* f = new QFormLayout();
    QLineEdit* name = new QLineEdit(mInstitution);
    QLineEdit* code = new QLineEdit();
    code->setPlaceholderText("XXXXX-XXXXX-XXXXX-XXXXX");
    code->setLayoutDirection(Qt::LeftToRight);
    f->addRow(tr8("שם המוסד:"), name);
    f->addRow(tr8("קוד הפעלה:"), code);
    v->addLayout(f);

    QLabel* err = new QLabel();
    err->setStyleSheet("color: #c0392b;");
    err->setWordWrap(true);
    v->addWidget(err);

    QLabel* contact = new QLabel(tr8("לרכישת רישיון: מירוטק פתרונות · 055-972-2233 · mirotechsol@gmail.com"));
    contact->setStyleSheet("color: #555; font-size: 11px;");
    v->addWidget(contact);

    QHBoxLayout* h = new QHBoxLayout();
    QPushButton* ok = new QPushButton(tr8("הפעל"));
    QPushButton* cancel = new QPushButton(tr8("סגור"));
    h->addStretch();
    h->addWidget(ok);
    h->addWidget(cancel);
    v->addLayout(h);

    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&]() {
        QString e;
        if (activate(name->text(), code->text(), &e)) {
            QMessageBox::information(&dlg, tr8("רישיון iBoard"),
                tr8("הרישיון הופעל בהצלחה!\n%1\n\nיש לסגור ולפתוח מחדש את iBoard כדי לפתוח את כל התוכן.").arg(statusText()));
            dlg.accept();
        } else {
            err->setText(e);
        }
    });

    dlg.exec();
}
