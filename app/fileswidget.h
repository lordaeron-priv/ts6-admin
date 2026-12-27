#pragma once

#include "session/querysession.h"
#include <QWidget>

class QComboBox;
class QTableWidget;
class QLabel;
class QPushButton;

// Per-channel file browser (ft* commands, SSH transport only).
// Upload/download run over TCP :30033 with ftkey (FileTransfer).
class FilesWidget : public QWidget {
    Q_OBJECT
public:
    explicit FilesWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    void loadChannels();
    void loadFiles();
    void uploadFile();
    void downloadFile();
    void deleteFile();
    void renameFile();
    void mkdir();
    QString curCid() const;
    QString fullPath(const QString& name) const;

    QuerySession* m_session;
    QComboBox* m_chanBox;
    QLabel* m_pathLabel;
    QLabel* m_status;
    QTableWidget* m_files;
    QString m_path = QStringLiteral("/");
    QString m_cpw; // Channel-Passwort (leer bei uns)
    int m_ftfidSeq = 100;
};
