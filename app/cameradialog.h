#ifndef CAMERADIALOG_H
#define CAMERADIALOG_H

#include <QDialog>
#include <QImage>
#include <QElapsedTimer>
#include <thread>

class QCamera;
class QLabel;
class QMediaCaptureSession;
class QVideoWidget;

// Shows a live camera preview and closes when a barcode is decoded.
// Usage (in the Read tab):
//     CameraDialog dialog(this);
//     if (dialog.exec() == QDialog::Accepted) {
//         QImage image = dialog.capturedImage();   // send this to the same code as "Upload Image"
//     }
class CameraDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CameraDialog(QWidget *parent = nullptr);
    ~CameraDialog() override;

    // The frame in which a barcode was decoded. Empty if the dialog was closed.
    QImage capturedImage() const;

private:
    QCamera *m_camera = nullptr;
    QMediaCaptureSession *m_session = nullptr;
    QVideoWidget *m_video = nullptr;
    QLabel *m_status = nullptr;
    QImage m_image;
    QElapsedTimer m_scanThrottle;
    bool m_scanInProgress = false;
    std::thread m_scanThread;
};

#endif // CAMERADIALOG_H
