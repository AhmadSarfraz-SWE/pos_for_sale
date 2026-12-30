#include "cameradialog.h"
#include "Barcode_Decoder.h"
#include "ImageScanner.h"

#include <QCamera>
#include <QCameraDevice>
#include <QElapsedTimer>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QPushButton>
#include <QVBoxLayout>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVideoWidget>
#include <QMetaObject>

#include <string>

CameraDialog::CameraDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Camera");
    resize(640, 520);
    auto *layout = new QVBoxLayout(this);

    m_status = new QLabel("Show a barcode to the camera. It will scan automatically.", this);
    layout->addWidget(m_status);

    // No camera connected: show a clear message instead of crashing.
    const QCameraDevice device = QMediaDevices::defaultVideoInput();
    if (device.isNull()) {
        m_status->setText("No camera found. Connect a camera and try again.");
        auto *closeButton = new QPushButton("Close", this);
        connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
        layout->addWidget(closeButton);
        return;
    }

    m_video = new QVideoWidget(this);
    m_video->setMinimumSize(480, 360);
    layout->addWidget(m_video, 1);

    m_camera = new QCamera(device, this);
    m_session = new QMediaCaptureSession(this);
    m_session->setCamera(m_camera);
    m_session->setVideoOutput(m_video);

    // Check frames periodically to keep barcode decoding from slowing preview.
    connect(m_video->videoSink(), &QVideoSink::videoFrameChanged, this,
            [this](const QVideoFrame &frame) {
                if (m_scanInProgress || (m_scanThrottle.isValid() && m_scanThrottle.elapsed() < 180))
                    return;
                m_scanThrottle.restart();
                m_scanInProgress = true;

                QImage image = frame.toImage();
                if (image.isNull()) {
                    m_scanInProgress = false;
                    return;
                }

                // Decode on a worker so the preview remains responsive.
                if (m_scanThread.joinable())
                    m_scanThread.join();
                const int maxWidth = 960;
                if (image.width() > maxWidth)
                    image = image.scaledToWidth(maxWidth, Qt::SmoothTransformation);

                m_scanThread = std::thread([this, image]() {
                    const std::string digits = decodeWidths(ImageScanner::getWidths(image));
                    QMetaObject::invokeMethod(this, [this, image, digits]() {
                        if (m_scanThread.joinable())
                            m_scanThread.join();
                        m_scanInProgress = false;
                        if (digits.empty())
                            return;

                        m_image = image;
                        m_status->setText("Barcode " + QString::fromStdString(digits) + " decoded.");
                        accept();
                    }, Qt::QueuedConnection);
                });
            });

    connect(m_camera, &QCamera::errorOccurred, this,
            [this](QCamera::Error, const QString &message) {
                m_status->setText("Camera error: " + message);
            });

    // Switch the camera off when the dialog closes.
    connect(this, &QDialog::finished, this, [this](int) {
        if (m_camera)
            m_camera->stop();
    });

    m_camera->start();
}

CameraDialog::~CameraDialog()
{
    if (m_camera)
        m_camera->stop();
    if (m_scanThread.joinable())
        m_scanThread.join();
}

QImage CameraDialog::capturedImage() const
{
    return m_image;
}
