#pragma once

#include <QDialog>

class QLineEdit;
class QPushButton;

namespace station {

// "Enter your card PIN": a masked box accepting 6 to 8 digits, OK and Cancel. Modal.
class PinDialog : public QDialog {
    Q_OBJECT

public:
    explicit PinDialog(QWidget* parent = nullptr);

    QString pin() const;

private:
    QLineEdit* pin_;
    QPushButton* ok_;
};

} // namespace station
