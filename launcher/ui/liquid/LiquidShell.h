// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QList>
#include <QWidget>
#include <functional>

class MinecraftInstance;
class QPalette;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;
class GlassButton;

// Appended to every theme so that all windows share the glass look.
QString liquidStyleSheet(const QPalette& palette);

// Sidebar + Home page around the existing instance view. Holds no game logic:
// every control forwards to a callback that MainWindow wires to its own slots.
class LiquidShell : public QWidget {
    Q_OBJECT
   public:
    struct Actions {
        std::function<void(const QString&)> select;
        std::function<void()> launch, addInstance, mods, settings, accounts, moreNews;
        std::function<MinecraftInstance*()> current;
        std::function<void(bool)> instancesShown;
    };
    struct News {
        QString title, link;
    };

    LiquidShell(QWidget* instancesPage, Actions actions, QWidget* parent = nullptr);
    void refresh();
    void setNews(const QList<News>& news);

   protected:
    void paintEvent(QPaintEvent*) override;
    void changeEvent(QEvent*) override;

   private:
    void showPage(int index);
    void applyStyle();

    Actions m_actions;
    QStackedWidget* m_stack;
    GlassButton *m_homeNav, *m_instancesNav, *m_play;
    QLabel *m_icon, *m_title, *m_details, *m_lastRun;
    QHBoxLayout* m_recent;
    QVBoxLayout* m_news;
    bool m_styling = false;
};
