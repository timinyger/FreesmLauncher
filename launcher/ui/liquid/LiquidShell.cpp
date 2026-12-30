// SPDX-License-Identifier: GPL-3.0-only
#include "LiquidShell.h"

#include <QDateTime>
#include <QEvent>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <algorithm>

#include "Application.h"
#include "InstanceList.h"
#include "settings/SettingsObject.h"
#include "icons/IconList.h"
#include "minecraft/Component.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

namespace {
bool isDark(const QWidget* w)
{
    return w->palette().color(QPalette::Window).lightness() < 128;
}

// Material surfaces are opaque and tonal; "active" ones take the pastel primary colour.
QColor tone(bool dark, int level)
{
    static const char* const darkTones[] = { "#101418", "#1b2025", "#2a3138", "#cfe9d8" };
    static const char* const lightTones[] = { "#f3f6ef", "#e6ece2", "#d8e1d4", "#2f5d45" };
    return QColor(dark ? darkTones[level] : lightTones[level]);
}

void paintSurface(QPainter& p, const QRectF& r, qreal radius, const QColor& fill)
{
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    p.drawRoundedRect(r, radius, radius);
}

class GlassPanel : public QFrame {
   public:
    using QFrame::QFrame;
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        paintSurface(p, rect(), 28, tone(isDark(this), 1));
    }
};

// Only one-colour glyphs can be recoloured; full-colour icon themes are left as they are.
bool isMonochrome(const QIcon& icon)
{
    const QImage image = icon.pixmap(20, 20).toImage();
    for (int y = 0; y < image.height(); y++)
        for (int x = 0; x < image.width(); x++) {
            const QColor color = image.pixelColor(x, y);
            if (color.alpha() > 128 && color.hsvSaturation() > 60)
                return false;
        }
    return true;
}

QLabel* label(const QString& text, const char* role)
{
    auto l = new QLabel(text);
    l->setProperty("role", role);
    l->setWordWrap(true);
    l->setTextFormat(Qt::PlainText);
    return l;
}

// The interface translations are downloaded from upstream and do not know the new strings.
QString say(const char* english, const char* russian)
{
    const auto language = APPLICATION->settings()->get("Language").toString();
    return language.startsWith("ru") ? QString::fromUtf8(russian) : QString::fromLatin1(english);
}
}  // namespace

QString liquidStyleSheet(const QPalette& palette)
{
    const bool dark = palette.color(QPalette::Window).lightness() < 128;
    QString css = R"(
QDialog, QMainWindow { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 @top, stop:0.55 @mid, stop:1 @end); }
QAbstractItemView { selection-background-color: @accent; selection-color: @on; }
QMenuBar, QStatusBar, QToolBar { background: transparent; border: none; }
QToolBar { spacing: 4px; padding: 6px; }
QMenuBar::item { padding: 4px 10px; border-radius: 8px; background: transparent; }
QMenuBar::item:selected { background: @hover; }
QMenu { background: @solid; border: 1px solid @rim; border-radius: 10px; padding: 6px; }
QMenu::item { padding: 6px 24px; border-radius: 7px; }
QMenu::item:selected { background: @accent; color: @on; }
QPushButton, QToolButton { background: @glass; border: 1px solid @rim; border-radius: 14px; padding: 6px 14px; }
QToolButton { padding: 5px 8px; }
QPushButton:hover, QToolButton:hover { background: @hover; }
QPushButton:pressed, QToolButton:pressed, QPushButton:checked, QToolButton:checked { background: @accent; color: @on; }
QPushButton:default { border: 1px solid @accent; }
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox, QPlainTextEdit, QTextEdit, QTextBrowser {
    background: @field; border: 1px solid @rim; border-radius: 9px; padding: 4px 8px; }
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid @accent; }
QComboBox QAbstractItemView { background: @solid; }
QTreeView, QListView, QTableView, QScrollArea { background: @field; border: 1px solid @rim; border-radius: 12px; }
QScrollArea > QWidget > QWidget { background: transparent; }
QHeaderView, QHeaderView::section { background: transparent; border: none; padding: 5px; }
QTabWidget::pane { background: @glass; border: 1px solid @rim; border-radius: 14px; }
QTabBar::tab { background: transparent; padding: 7px 16px; border-radius: 9px; margin: 2px; }
QTabBar::tab:selected { background: @hover; }
QGroupBox { background: @glass; border: 1px solid @rim; border-radius: 12px; margin-top: 18px; padding-top: 8px; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; }
QListView#PageView { background: @glass; border: 1px solid @rim; border-radius: 16px; padding: 4px; outline: none; }
QListView#PageView::item { background: transparent; border: none; border-radius: 10px; padding: 7px; margin: 2px; }
QListView#PageView::item:hover { background: @hover; }
QListView#PageView::item:selected { background: @accent; color: @on; }
QRadioButton::indicator, QCheckBox::indicator, QAbstractItemView::indicator {
    width: 14px; height: 14px; background: @field; border: 1px solid @rim; }
QRadioButton::indicator { border-radius: 8px; }
QCheckBox::indicator, QAbstractItemView::indicator { border-radius: 4px; }
QCheckBox::indicator:checked, QAbstractItemView::indicator:checked { background: @accent; border: 1px solid @on; }
QRadioButton::indicator:checked { width: 6px; height: 6px; background: @on; border: 5px solid @accent; }
QComboBox::drop-down { border: none; width: 22px; }
QToolButton::menu-button { border: none; border-left: 1px solid @rim; width: 18px; }
QProgressBar { background: @field; border: none; border-radius: 6px; text-align: center; }
QProgressBar::chunk { background: @accent; border-radius: 6px; }
QScrollBar:vertical { background: transparent; width: 10px; }
QScrollBar:horizontal { background: transparent; height: 10px; }
QScrollBar::handle { background: @rim; border-radius: 4px; min-height: 30px; min-width: 30px; margin: 1px; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }
)";
    const std::pair<const char*, const char*> colors[] = {
        { "@top", dark ? "#101418" : "#f3f6ef" },
        { "@mid", dark ? "#101418" : "#f3f6ef" },
        { "@end", dark ? "#101418" : "#f3f6ef" },
        { "@solid", dark ? "#1b2025" : "#ffffff" },
        { "@glass", dark ? "#1b2025" : "#e6ece2" },
        { "@hover", dark ? "#36404a" : "#cbd8c6" },
        { "@field", dark ? "#2a3138" : "#ffffff" },
        { "@rim", dark ? "#3a434c" : "#b9c4b4" },
        { "@accent", dark ? "#cfe9d8" : "#2f5d45" },
        { "@on", dark ? "#101418" : "#ffffff" },
    };
    for (const auto& [key, value] : colors)
        css.replace(QLatin1String(key), QLatin1String(value));
    return css;
}

// Capsule button with animated hover and press; "primary" is tinted.
class GlassButton : public QPushButton {
   public:
    GlassButton(const QString& text, bool primary = false, bool flat = false) : QPushButton(text), m_primary(primary), m_flat(flat)
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(primary ? 64 : 46);
        setIconSize({ 20, 20 });
        m_anim.setDuration(160);
        m_anim.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_hover = v.toReal();
            update();
        });
    }
    QSize sizeHint() const override { return { fontMetrics().horizontalAdvance(text()) + (icon().isNull() ? 44 : 72), minimumHeight() }; }

   protected:
    void enterEvent(QEnterEvent* e) override
    {
        fade(1);
        QPushButton::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        fade(0);
        QPushButton::leaveEvent(e);
    }
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool dark = isDark(this);
        QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
        if (isDown())
            r.adjust(2, 1, -2, -1);
        const qreal radius = r.height() / 2;
        if (!isEnabled())
            p.setOpacity(0.45);
        const bool active = m_primary || isChecked();
        QColor fill = tone(dark, active ? 3 : 2);
        if (m_flat && !active)
            fill.setAlphaF(float(m_hover));
        else
            fill = dark ? fill.lighter(100 + int(10 * m_hover)) : fill.darker(100 + int(8 * m_hover));
        paintSurface(p, r, radius, fill);
        const QColor ink = active ? tone(dark, 0) : palette().color(QPalette::WindowText);
        if (hasFocus()) {
            p.setPen(QPen(palette().color(QPalette::WindowText), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, radius, radius);
        }
        p.setPen(ink);
        QRectF content = r.adjusted(16, 0, -16, 0);
        if (!icon().isNull()) {
            const QRect spot(int(content.left()), int(content.center().y()) - 10, 20, 20);
            if (m_flat && isMonochrome(icon())) {
                QPixmap glyph = icon().pixmap(spot.size(), devicePixelRatioF());
                QPainter tint(&glyph);
                tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
                tint.fillRect(glyph.rect(), ink);
                tint.end();
                p.drawPixmap(spot, glyph);
            } else {
                icon().paint(&p, spot);
            }
            content.adjust(30, 0, 0, 0);
        }
        p.drawText(content, (m_flat ? Qt::AlignLeft : Qt::AlignHCenter) | Qt::AlignVCenter,
                   fontMetrics().elidedText(text(), Qt::ElideRight, int(content.width())));
    }

   private:
    void fade(qreal to)
    {
        m_anim.stop();
        m_anim.setStartValue(m_hover);
        m_anim.setEndValue(to);
        m_anim.start();
    }
    bool m_primary, m_flat;
    qreal m_hover = 0;
    QVariantAnimation m_anim;
};

LiquidShell::LiquidShell(QWidget* instancesPage, Actions actions, QWidget* parent) : QWidget(parent), m_actions(std::move(actions))
{
    setObjectName("liquidShell");
    auto root = new QHBoxLayout(this);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(14);

    auto side = new GlassPanel;
    side->setFixedWidth(200);
    auto nav = new QVBoxLayout(side);
    nav->setContentsMargins(10, 16, 10, 16);
    auto add = [nav](const QString& text, const QString& icon) {
        auto b = new GlassButton(text, false, true);
        b->setIcon(QIcon::fromTheme(icon));
        nav->addWidget(b);
        return b;
    };
    m_homeNav = add(say("Home", "Главная"), "news");
    m_instancesNav = add(say("Instances", "Сборки"), "viewfolder");
    for (auto b : { m_homeNav, m_instancesNav })
        b->setCheckable(true);
    auto downloads = add(say("Downloads", "Загрузки"), "new");
    auto mods = add(say("Mods", "Моды"), "loadermods");
    nav->addStretch();
    auto settings = add(say("Settings", "Настройки"), "settings");
    auto accounts = add(say("Accounts", "Аккаунты"), "accounts");
    connect(m_homeNav, &QPushButton::clicked, this, [this] { showPage(0); });
    connect(m_instancesNav, &QPushButton::clicked, this, [this] { showPage(1); });
    connect(downloads, &QPushButton::clicked, this, [this] { m_actions.addInstance(); });
    connect(mods, &QPushButton::clicked, this, [this] { m_actions.mods(); });
    connect(settings, &QPushButton::clicked, this, [this] { m_actions.settings(); });
    connect(accounts, &QPushButton::clicked, this, [this] { m_actions.accounts(); });
    root->addWidget(side);

    auto home = new QWidget;
    auto page = new QVBoxLayout(home);
    page->setContentsMargins(0, 0, 0, 0);
    page->setSpacing(14);

    auto hero = new GlassPanel;
    hero->setMinimumHeight(220);
    auto h = new QHBoxLayout(hero);
    h->setContentsMargins(28, 28, 28, 28);
    h->setSpacing(24);
    m_icon = new QLabel;
    m_icon->setFixedSize(112, 112);
    h->addWidget(m_icon);
    auto info = new QVBoxLayout;
    info->addStretch();
    info->addWidget(m_title = label({}, "title"));
    info->addWidget(m_details = label({}, "secondary"));
    info->addWidget(m_lastRun = label({}, "secondary"));
    info->addStretch();
    h->addLayout(info, 1);
    m_play = new GlassButton(say("Play", "Играть"), true);
    m_play->setMinimumWidth(150);
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_actions.current())
            m_actions.launch();
        else
            m_actions.addInstance();
    });
    h->addWidget(m_play, 0, Qt::AlignBottom);
    page->addWidget(hero);

    page->addWidget(label(say("Recently played", "Недавние"), "heading"));
    m_recent = new QHBoxLayout;
    page->addLayout(m_recent);

    auto newsPanel = new GlassPanel;
    auto n = new QVBoxLayout(newsPanel);
    n->setContentsMargins(20, 16, 20, 16);
    n->addWidget(label(say("News", "Новости"), "heading"));
    m_news = new QVBoxLayout;
    n->addLayout(m_news);
    auto more = new GlassButton(say("All news", "Все новости"));
    connect(more, &QPushButton::clicked, this, [this] { m_actions.moreNews(); });
    n->addWidget(more, 0, Qt::AlignLeft);
    page->addWidget(newsPanel);
    page->addStretch();

    m_stack = new QStackedWidget;
    m_stack->addWidget(home);
    m_stack->addWidget(instancesPage);
    root->addWidget(m_stack, 1);

    applyStyle();
    setNews({});
    showPage(0);
}

void LiquidShell::showPage(int index)
{
    const bool changed = m_stack->currentIndex() != index;
    m_stack->setCurrentIndex(index);
    m_homeNav->setChecked(index == 0);
    m_instancesNav->setChecked(index == 1);
    m_actions.instancesShown(index == 1);
    if (!changed)
        return;
    QWidget* page = m_stack->currentWidget();
    auto effect = new QGraphicsOpacityEffect(page);
    page->setGraphicsEffect(effect);
    auto anim = new QPropertyAnimation(effect, "opacity", effect);
    anim->setDuration(220);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    // drop the effect afterwards so the page is not composited offscreen forever
    connect(anim, &QPropertyAnimation::finished, page, [page] { page->setGraphicsEffect(nullptr); });
    anim->start();
}

void LiquidShell::refresh()
{
    auto current = m_actions.current();
    m_play->setText(!current ? say("Create instance", "Создать сборку") : current->isRunning() ? say("Running", "Запущено") : say("Play", "Играть"));
    m_play->setEnabled(!current || (current->canLaunch() && !current->isRunning()));
    m_title->setText(current ? current->name() : say("No instance selected", "Сборка не выбрана"));
    m_icon->setPixmap(current ? APPLICATION->icons()->getIcon(current->iconKey()).pixmap(112, 112) : APPLICATION->logo().pixmap(112, 112));

    QString details, lastRun;
    if (current) {
        auto profile = current->getPackProfile();
        if (!profile->getComponent("net.minecraft"))
            (void)profile->reload(Net::Mode::Offline);
        // cachedVersion is only filled in once metadata has been resolved
        auto versionOf = [profile](const QString& uid) {
            auto component = profile->getComponent(uid);
            if (!component)
                return QString();
            return component->getVersion().isEmpty() ? component->m_version : component->getVersion();
        };
        QString loader = "Vanilla";
        const QList<std::pair<QString, QString>> loaders{ { "net.neoforged", "NeoForge" },
                                                          { "net.minecraftforge", "Forge" },
                                                          { "net.fabricmc.fabric-loader", "Fabric" },
                                                          { "org.quiltmc.quilt-loader", "Quilt" },
                                                          { "com.mumfrey.liteloader", "LiteLoader" } };
        for (const auto& [uid, name] : loaders) {
            const auto version = versionOf(uid);
            if (!version.isEmpty()) {
                loader = name + " " + version;
                break;
            }
        }
        details = "Minecraft " + versionOf("net.minecraft") + ", " + loader;
        lastRun = current->lastLaunch() > 0
                      ? say("Last played %1", "Последний запуск: %1").arg(QLocale().toString(QDateTime::fromMSecsSinceEpoch(current->lastLaunch()), QLocale::ShortFormat))
                      : say("Not played yet", "Ещё не запускалась");
    }
    m_details->setText(details);
    m_lastRun->setText(lastRun);

    while (auto item = m_recent->takeAt(0)) {
        if (item->widget())
            item->widget()->deleteLater();
        delete item;
    }
    QList<MinecraftInstance*> played;
    auto list = APPLICATION->instances();
    for (int i = 0; i < list->count(); i++)
        if (list->at(i)->lastLaunch() > 0)
            played.append(list->at(i));
    std::sort(played.begin(), played.end(), [](auto a, auto b) { return a->lastLaunch() > b->lastLaunch(); });
    for (auto inst : played.mid(0, 4)) {
        auto b = new GlassButton(inst->name());
        b->setIcon(APPLICATION->icons()->getIcon(inst->iconKey()));
        b->setMinimumHeight(72);
        connect(b, &QPushButton::clicked, this, [this, id = inst->id()] { m_actions.select(id); });
        m_recent->addWidget(b, 1);
    }
    if (played.isEmpty())
        m_recent->addWidget(label(say("Instances you launch will appear here.", "Здесь появятся запущенные сборки."), "secondary"));
}

void LiquidShell::setNews(const QList<News>& news)
{
    while (auto item = m_news->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    for (const auto& entry : news.mid(0, 3)) {
        auto l = new QLabel(QString("<a href=\"%1\">%2</a>").arg(entry.link.toHtmlEscaped(), entry.title.toHtmlEscaped()));
        l->setOpenExternalLinks(true);
        l->setWordWrap(true);
        m_news->addWidget(l);
    }
    if (news.isEmpty())
        m_news->addWidget(label(say("No news loaded.", "Новости не загружены."), "secondary"));
}

void LiquidShell::applyStyle()
{
    m_styling = true;
    const QString secondary = isDark(this) ? "#aab4c8" : "#55617a";
    setStyleSheet("QLabel[role=\"title\"] { font-size: 28px; font-weight: 600; }"
                  "QLabel[role=\"heading\"] { font-size: 15px; font-weight: 600; }"
                  "QLabel[role=\"secondary\"] { color: " + secondary + "; }"
                  "InstanceView { background: transparent; border: none; }");
    m_styling = false;
}

void LiquidShell::changeEvent(QEvent* e)
{
    // follows the theme chosen in Settings, light or dark
    if (e->type() == QEvent::PaletteChange && !m_styling)
        applyStyle();
    QWidget::changeEvent(e);
}

void LiquidShell::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const bool dark = isDark(this);
    p.fillRect(rect(), tone(dark, 0));
}
