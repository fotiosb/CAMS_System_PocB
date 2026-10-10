#pragma once

#include <QDialog>

namespace station {

// A modal message: a large headline, a line below it and OK, on a coloured background.
class ResultDialog : public QDialog {
    Q_OBJECT

public:
    enum class Tone { Success, Failure, Neutral };

    ResultDialog(Tone tone, const QString& headline, const QString& detail, QWidget* parent = nullptr);
};

} // namespace station
