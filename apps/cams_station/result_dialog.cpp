#include "result_dialog.h"

#include <QColor>
#include <QDialogButtonBox>
#include <QLabel>
#include <QVBoxLayout>

namespace station {

namespace {

QColor background(ResultDialog::Tone tone)
{
    switch (tone) {
    case ResultDialog::Tone::Success: return QColor(0x2e, 0x7d, 0x32);
    case ResultDialog::Tone::Failure: return QColor(0xc6, 0x28, 0x28);
    case ResultDialog::Tone::Neutral: break;
    }
    return QColor(0x45, 0x5a, 0x64);
}

QLabel* label(const QString& text, double scale, bool bold, QWidget* parent)
{
    auto* result = new QLabel(text, parent);
    result->setTextFormat(Qt::PlainText);
    result->setAlignment(Qt::AlignCenter);
    result->setWordWrap(true);
    QFont font = result->font();
    font.setPointSizeF(font.pointSizeF() * scale);
    font.setBold(bold);
    result->setFont(font);
    return result;
}

} // namespace

ResultDialog::ResultDialog(Tone tone, const QString& headline, const QString& detail, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("CAMS Clinician Login"));
    setModal(true);
    setAttribute(Qt::WA_DeleteOnClose);

    // A style sheet, not the palette: the native Windows styles ignore a dialog's palette background.
    setObjectName(QStringLiteral("resultDialog"));
    setStyleSheet(QStringLiteral("#resultDialog { background-color: %1; } QLabel { color: white; }")
                      .arg(background(tone).name()));

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok, this);
    buttons->setCenterButtons(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);

    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(32, 28, 32, 20);
    column->setSpacing(14);
    column->addWidget(label(headline, 2.0, true, this));
    if (!detail.isEmpty()) column->addWidget(label(detail, 1.3, false, this));
    column->addWidget(buttons);
    setMinimumWidth(420);
}

} // namespace station
