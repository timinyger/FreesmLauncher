// SPDX-License-Identifier: GPL-3.0-only
#include "TitleBar.h"

#include <QApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMainWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QWindow>

namespace {
constexpr int barHeight = 38;
constexpr int grip = 6;

class TitleBar : public QWidget {
   public:
    explicit TitleBar(QMainWindow* window) : QWidget(window), m_window(window)
    {
        auto row = new QHBoxLayout(this);
        row->setContentsMargins(14, 4, 8, 4);
        row->setSpacing(6);
        auto title = new QLabel(window->windowTitle());
        title->setAttribute(Qt::WA_TransparentForMouseEvents);
        row->addWidget(title, 1);
        QObject::connect(window, &QWidget::windowTitleChanged, title, &QLabel::setText);

        auto add = [this, row](const QString& text, const QString& hover) {
            auto button = new QToolButton;
            button->setText(text);
            button->setFixedSize(30, 30);
            button->setStyleSheet("QToolButton { border: none; border-radius: 15px; padding: 0; background: transparent; }"
                                  "QToolButton:hover { background: " +
                                  hover + "; }");
            row->addWidget(button);
            return button;
        };
        QObject::connect(add(QString::fromUtf8("\u2013"), "rgba(128,128,128,90)"), &QToolButton::clicked, window, &QWidget::showMinimized);
        QObject::connect(add(QString::fromUtf8("\u25a1"), "rgba(128,128,128,90)"), &QToolButton::clicked, this, [this] { toggle(); });
        QObject::connect(add(QString::fromUtf8("\u00d7"), "#e0443e"), &QToolButton::clicked, window, &QWidget::close);
        qApp->installEventFilter(this);
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (watched == m_window && (event->type() == QEvent::Resize || event->type() == QEvent::WindowStateChange)) {
            setGeometry(0, 0, m_window->width(), barHeight);
            raise();
            round();
        }
        // resizing: a frameless window has no system border to drag
        auto widget = qobject_cast<QWidget*>(watched);
        if (event->type() == QEvent::MouseButtonPress && widget && widget->window() == m_window && !m_window->isMaximized()) {
            auto mouse = static_cast<QMouseEvent*>(event);
            const QPoint at = m_window->mapFromGlobal(mouse->globalPosition().toPoint());
            Qt::Edges edges;
            if (at.x() < grip)
                edges |= Qt::LeftEdge;
            if (at.x() >= m_window->width() - grip)
                edges |= Qt::RightEdge;
            if (at.y() < grip)
                edges |= Qt::TopEdge;
            if (at.y() >= m_window->height() - grip)
                edges |= Qt::BottomEdge;
            if (edges && mouse->button() == Qt::LeftButton && m_window->windowHandle()) {
                m_window->windowHandle()->startSystemResize(edges);
                return true;
            }
        }
        return false;
    }

   protected:
    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() == Qt::LeftButton && m_window->windowHandle())
            m_window->windowHandle()->startSystemMove();
    }
    void mouseDoubleClickEvent(QMouseEvent*) override { toggle(); }

   private:
    void toggle() { m_window->isMaximized() ? m_window->showNormal() : m_window->showMaximized(); }
    void round()
    {
        if (m_window->isMaximized() || m_window->isFullScreen()) {
            m_window->clearMask();
            return;
        }
        QPainterPath path;
        path.addRoundedRect(QRectF(m_window->rect()), 16, 16);
        m_window->setMask(QRegion(path.toFillPolygon().toPolygon()));
    }
    QMainWindow* m_window;
};
}  // namespace

void installGlassTitleBar(QMainWindow* window)
{
    window->setWindowFlag(Qt::FramelessWindowHint);
    window->setContentsMargins(0, barHeight, 0, 0);
    auto bar = new TitleBar(window);
    bar->setGeometry(0, 0, window->width(), barHeight);
}
