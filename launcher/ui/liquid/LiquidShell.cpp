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
#include "icons/IconList.h"
#include "minecraft/Component.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

namespace {
bool isDark(const QWidget* w)
{
    return w->palette().color(QPalette::Window).lightness() < 128;
}

// One glass surface: translucent body, specular top edge, hairline rim.
void paintGlass(QPainter& p, QRectF r, qreal radius, bool dark, int lift)
{
    p.setRenderHint(QPainter::Antialiasing);
    r.adjust(0.5, 0.5, -0.5, -0.5);
    QLinearGradient body(r.topLeft(), r.bottomRight());
    body.setColorAt(0, QColor(255, 255, 255, (dark ? 30 : 175) + lift));
    body.setColorAt(1, QColor(255, 255, 255, (dark ? 12 : 105) + lift));
    QLinearGradient rim(r.topLeft(), r.bottomLeft());
    rim.setColorAt(0, QColor(255, 255, 255, dark ? 100 : 255));
    rim.setColorAt(0.5, QColor(255, 255, 255, dark ? 20 : 110));
    rim.setColorAt(1, QColor(255, 255, 255, dark ? 45 : 190));
    p.setBrush(body);
    p.setPen(QPen(QBrush(rim), 1));
    p.drawRoundedRect(r, radius, radius);
}

class GlassPanel : public QFrame {
   public:
    using QFrame::QFrame;
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        paintGlass(p, rect(), 22, isDark(this), 0);
    }
};

QLabel* label(const QString& text, const char* role)
{
    auto l = new QLabel(text);
    l->setProperty("role", role);
    l->setWordWrap(true);
    l->setTextFormat(Qt::PlainText);
    return l;
}
}  // namespace

// Capsule button with animated hover and press; "primary" is tinted.
class GlassButton : public QPushButton {
   public:
    GlassButton(const QString& text, bool primary = false, bool flat = false) : QPushButton(text), m_primary(primary), m_flat(flat)
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(primary ? 48 : 38);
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
        if (m_primary) {
            QLinearGradient tint(r.topLeft(), r.bottomLeft());
            tint.setColorAt(0, QColor(72, 160, 255).lighter(100 + int(12 * m_hover)));
            tint.setColorAt(1, QColor(10, 100, 230).lighter(100 + int(12 * m_hover)));
            p.setPen(QPen(QColor(255, 255, 255, 120), 1));
            p.setBrush(tint);
            p.drawRoundedRect(r, radius, radius);
        } else if (!m_flat || isChecked() || m_hover > 0) {
            p.save();
            if (m_flat && !isChecked())
                p.setOpacity(m_hover * 0.6);
            paintGlass(p, r, radius, dark, isChecked() ? 30 : int(18 * m_hover));
            p.restore();
        }
        if (hasFocus()) {
            p.setPen(QPen(QColor(72, 160, 255), 2));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(r, radius, radius);
        }
        p.setPen(m_primary ? Qt::white : palette().color(QPalette::WindowText));
        QRectF content = r.adjusted(16, 0, -16, 0);
        if (!icon().isNull()) {
            icon().paint(&p, QRect(int(content.left()), int(content.center().y()) - 10, 20, 20));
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
    m_homeNav = add(tr("Home"), "news");
    m_instancesNav = add(tr("Instances"), "viewfolder");
    for (auto b : { m_homeNav, m_instancesNav })
        b->setCheckable(true);
    auto downloads = add(tr("Downloads"), "new");
    auto mods = add(tr("Mods"), "loadermods");
    nav->addStretch();
    auto settings = add(tr("Settings"), "settings");
    auto accounts = add(tr("Accounts"), "accounts");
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
    m_play = new GlassButton(tr("Play"), true);
    m_play->setMinimumWidth(150);
    connect(m_play, &QPushButton::clicked, this, [this] {
        if (m_actions.current())
            m_actions.launch();
        else
            m_actions.addInstance();
    });
    h->addWidget(m_play, 0, Qt::AlignBottom);
    page->addWidget(hero);

    page->addWidget(label(tr("Recently played"), "heading"));
    m_recent = new QHBoxLayout;
    page->addLayout(m_recent);

    auto newsPanel = new GlassPanel;
    auto n = new QVBoxLayout(newsPanel);
    n->setContentsMargins(20, 16, 20, 16);
    n->addWidget(label(tr("News"), "heading"));
    m_news = new QVBoxLayout;
    n->addLayout(m_news);
    auto more = new GlassButton(tr("All news"));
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
    m_play->setText(!current ? tr("Create instance") : current->isRunning() ? tr("Running") : tr("Play"));
    m_play->setEnabled(!current || (current->canLaunch() && !current->isRunning()));
    m_title->setText(current ? current->name() : tr("No instance selected"));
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
                      ? tr("Last played %1").arg(QLocale().toString(QDateTime::fromMSecsSinceEpoch(current->lastLaunch()), QLocale::ShortFormat))
                      : tr("Not played yet");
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
        connect(b, &QPushButton::clicked, this, [this, id = inst->id()] { m_actions.select(id); });
        m_recent->addWidget(b, 1);
    }
    if (played.isEmpty())
        m_recent->addWidget(label(tr("Instances you launch will appear here."), "secondary"));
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
        m_news->addWidget(label(tr("No news loaded."), "secondary"));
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
    p.fillRect(rect(), dark ? QColor(17, 21, 34) : QColor(226, 232, 244));
    auto glow = [&](qreal x, qreal y, QColor c) {
        QRadialGradient g(width() * x, height() * y, std::max(width(), height()) * 0.55);
        c.setAlpha(dark ? 120 : 150);
        g.setColorAt(0, c);
        c.setAlpha(0);
        g.setColorAt(1, c);
        p.fillRect(rect(), g);
    };
    glow(0.05, 0.1, QColor(70, 120, 255));
    glow(0.95, 0.15, QColor(150, 90, 230));
    glow(0.7, 1.0, QColor(40, 190, 160));
}
