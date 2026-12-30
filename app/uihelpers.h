#ifndef UIHELPERS_H
#define UIHELPERS_H

#include <QLabel>
#include <QStyle>
#include <QString>

// Shows a message in a label using the existing QLabel[error="true"] style.
inline void setMessage(QLabel *label, const QString &text, bool error = false)
{
    label->setText(text);
    label->setProperty("error", error);
    label->style()->unpolish(label);
    label->style()->polish(label);
}

#endif // UIHELPERS_H
