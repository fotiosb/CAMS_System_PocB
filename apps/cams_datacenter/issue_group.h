#pragma once

#include "cams/card_status.h"
#include "cams/issuance.h"
#include "cams/paths.h"
#include "cams/reader_select.h"

#include <QGroupBox>

#include <optional>
#include <vector>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

namespace cams {
class Logger;
}

namespace datacenter {

class TaskRunner;

// Issue a card: reader choice, card status, clinician fields, PINs, the Issue button and a busy indicator.
class IssueGroup : public QGroupBox {
    Q_OBJECT

public:
    IssueGroup(cams::DataLayout layout, cams::Logger& logger, TaskRunner& runner, QWidget* parent = nullptr);

    // Lists the readers in the background, then reads the selected card.
    void refreshReaders();
    void setRootReady(bool ready);

private:
    void populateReaders(const std::vector<cams::ReaderInfo>& readers);
    void refreshCardStatus();
    void showCardStatus(const cams::CardStatus& status);
    void issue();
    void showIssued(const cams::IssueRequest& request, const cams::IssueResult& result);
    std::optional<cams::ReaderInfo> selectedReader() const;
    // Why the Issue button is disabled, or empty when the form is complete.
    QString missingInput() const;
    void updateEnabled();

    cams::DataLayout layout_;
    cams::Logger& logger_;
    TaskRunner& runner_;
    bool rootReady_ = false;

    QWidget* form_;
    QComboBox* reader_;
    QPushButton* refresh_;
    QLabel* cardStatus_;
    QLineEdit* name_;
    QLineEdit* username_;
    QLineEdit* password_;
    QLineEdit* clinic_;
    QLineEdit* currentPin_;
    QLineEdit* newPin_;
    QLineEdit* confirmPin_;
    QCheckBox* replace_;
    QPushButton* issue_;
    QLabel* hint_;
};

} // namespace datacenter
