#include "pin_dialog.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

namespace station {

PinDialog::PinDialog(QWidget* parent) : QDialog(parent), pin_(new QLineEdit(this))
{
    setWindowTitle(tr("Card PIN"));
    setModal(true);

    auto* label = new QLabel(tr("Enter your card PIN"), this);
    label->setTextFormat(Qt::PlainText);
    QFont font = label->font();
    font.setPointSizeF(font.pointSizeF() * 1.4);
    label->setFont(font);

    pin_->setEchoMode(QLineEdit::Password);
    pin_->setMaxLength(8);
    pin_->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[0-9]{6,8}")), pin_));
    pin_->setPlaceholderText(tr("6 to 8 digits"));
    pin_->setFont(font);
    label->setBuddy(pin_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    ok_ = buttons->button(QDialogButtonBox::Ok);
    ok_->setEnabled(false);
    connect(pin_, &QLineEdit::textChanged, this, [this] { ok_->setEnabled(pin_->hasAcceptableInput()); });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (pin_->hasAcceptableInput()) accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* column = new QVBoxLayout(this);
    column->addWidget(label);
    column->addWidget(pin_);
    column->addWidget(buttons);
    setMinimumWidth(320);
}

QString PinDialog::pin() const
{
    return pin_->text();
}

} // namespace station
