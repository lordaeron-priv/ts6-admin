#pragma once

#include "session/connectionprofile.h"
#include <QDialog>

class QListWidget;
class QLineEdit;
class QSpinBox;
class QRadioButton;

// Favoriten-Verwaltung + Verbinden-Dialog.
class ConnectionDialog : public QDialog {
    Q_OBJECT
public:
    ConnectionDialog(ProfileStore* store, QWidget* parent = nullptr);
    ConnectionProfile selectedProfile() const { return m_selected; }

private:
    void reload();
    void toForm(const ConnectionProfile& p);
    ConnectionProfile fromForm() const;

    ProfileStore* m_store;
    QListWidget* m_list;
    QLineEdit *m_name, *m_host, *m_apiKey, *m_sshUser, *m_sshPass;
    QSpinBox *m_httpPort, *m_sshPort;
    QRadioButton *m_rbWeb, *m_rbSsh;
    ConnectionProfile m_selected;
};
