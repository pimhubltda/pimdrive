/*
 * SPDX-FileCopyrightText: 2026 PIMHub LTDA
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "traypanel.h"

#include <QAbstractButton>
#include <QCloseEvent>
#include <QEvent>
#include <QFileInfo>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHash>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <chrono>

using namespace std::chrono_literals;

namespace OCC
{

namespace
{

constexpr auto cardWidth = 380;
constexpr auto cardRadius = 10;
constexpr auto shadowWidth = 12;
constexpr auto sideMargin = 16;
constexpr auto logoSize = 40;
constexpr auto titleFontSize = 17;
constexpr auto fileFontSize = 14;
constexpr auto statusFontSize = 13;
constexpr auto smallFontSize = 12;
constexpr auto badgeFontSize = 11;
constexpr auto badgeWidth = 38;
constexpr auto badgeHeight = 44;
constexpr auto badgeLabelHeight = 17;
constexpr auto fileRowHeight = 76;
constexpr auto fileRowPadding = 11;
// Half a row shows that the list goes on.
constexpr auto listHeight = 6 * fileRowHeight + fileRowHeight / 2;
constexpr auto smallestListHeight = 2 * fileRowHeight + fileRowHeight / 2;
constexpr auto screenMargin = 24;
constexpr auto fileNameHeight = 20;
constexpr auto fileDetailHeight = 17;
constexpr auto badgeSpacing = 14;
constexpr auto glyphSize = 20;
constexpr auto glyphViewBox = 24.0;
constexpr auto glyphPenWidth = 1.7;
constexpr auto actionHeight = 60;
constexpr auto alertHeight = 44;
constexpr auto pillHeight = 32;
constexpr auto darkLightnessLimit = 128;
// The tray area can take the focus back right after the click that opened the panel.
constexpr auto focusGracePeriod = 300ms;

struct Colors
{
    QColor card;
    QColor border;
    QColor line;
    QColor hover;
    QColor title;
    QColor text;
    QColor secondary;
    QColor link;
    QColor ok;
    QColor attention;
    QColor error;
    QColor alertBackground;
    QColor paper;
};

const Colors &colorsFor(const QWidget *widget)
{
    static const auto light = Colors{
        .card = 0xFFFFFF,
        .border = 0xA9B8C9,
        .line = 0xDCE3EB,
        .hover = 0xEDF1F6,
        .title = 0x00274C,
        .text = 0x14263A,
        .secondary = 0x4A5B6E,
        .link = 0x0A58A8,
        .ok = 0x1B6B3A,
        .attention = 0x8A5A00,
        .error = 0xB3261E,
        .alertBackground = 0xFFF4CC,
        .paper = 0xFFFFFF,
    };
    static const auto dark = Colors{
        .card = 0x17212C,
        .border = 0x3A4A5B,
        .line = 0x2B3947,
        .hover = 0x223140,
        .title = 0xF2F6FA,
        .text = 0xE6EDF4,
        .secondary = 0xA9B8C9,
        .link = 0x86B9F2,
        .ok = 0x74D19B,
        .attention = 0xFFCB05,
        .error = 0xFF9A92,
        .alertBackground = 0x3B3212,
        .paper = 0x22303D,
    };
    return widget->window()->palette().color(QPalette::Window).lightness() < darkLightnessLimit ? dark : light;
}

QFont fontOfSize(const QWidget *widget, const int pixelSize, const QFont::Weight weight = QFont::Normal)
{
    auto font = widget->font();
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    return font;
}

void drawFocusFrame(QPainter &painter, const QWidget *widget)
{
    painter.setPen(QPen{colorsFor(widget).link, 2});
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(QRectF{widget->rect()}.adjusted(2, 2, -2, -2), 4, 4);
}

enum class Glyph {
    None,
    Folder,
    External,
    Trash,
    Pause,
    Play,
    Settings,
};

QPainterPath glyphPath(const Glyph glyph)
{
    auto path = QPainterPath{};
    switch (glyph) {
    case Glyph::None:
        break;
    case Glyph::Folder:
        path.addPolygon(QPolygonF{{3, 6}, {9, 6}, {11, 8}, {21, 8}, {21, 19}, {3, 19}, {3, 6}});
        break;
    case Glyph::External:
        path.addPolygon(QPolygonF{{14, 4}, {20, 4}, {20, 10}});
        path.moveTo(20, 4);
        path.lineTo(11, 13);
        path.addPolygon(QPolygonF{{18, 14}, {18, 20}, {4, 20}, {4, 6}, {10, 6}});
        break;
    case Glyph::Trash:
        path.moveTo(4, 6.5);
        path.lineTo(20, 6.5);
        path.addPolygon(QPolygonF{{9, 6.5}, {9, 4}, {15, 4}, {15, 6.5}});
        path.addPolygon(QPolygonF{{6, 6.5}, {7, 20}, {17, 20}, {18, 6.5}});
        path.moveTo(10.2, 10);
        path.lineTo(10.5, 16.5);
        path.moveTo(13.8, 10);
        path.lineTo(13.5, 16.5);
        break;
    case Glyph::Pause:
        path.moveTo(8, 5);
        path.lineTo(8, 19);
        path.moveTo(16, 5);
        path.lineTo(16, 19);
        break;
    case Glyph::Play:
        path.addPolygon(QPolygonF{{8, 5}, {19, 12}, {8, 19}, {8, 5}});
        break;
    case Glyph::Settings:
        path.moveTo(4, 7);
        path.lineTo(13, 7);
        path.moveTo(17, 7);
        path.lineTo(20, 7);
        path.moveTo(4, 17);
        path.lineTo(7, 17);
        path.moveTo(11, 17);
        path.lineTo(20, 17);
        path.addEllipse(QPointF{15, 7}, 2, 2);
        path.addEllipse(QPointF{9, 17}, 2, 2);
        break;
    }
    return path;
}

void drawGlyph(QPainter &painter, const Glyph glyph, const QPointF &topLeft, const QColor &color)
{
    painter.save();
    painter.translate(topLeft);
    painter.scale(glyphSize / glyphViewBox, glyphSize / glyphViewBox);
    painter.setPen(QPen{color, glyphPenWidth, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin});
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(glyphPath(glyph));
    painter.restore();
}

struct Badge
{
    QString label;
    QColor color;
};

Badge badgeFor(const QString &fileName)
{
    static const auto labels = QHash<QString, QString>{
        {QStringLiteral("docx"), QStringLiteral("DOC")},
        {QStringLiteral("odt"), QStringLiteral("DOC")},
        {QStringLiteral("rtf"), QStringLiteral("DOC")},
        {QStringLiteral("xlsx"), QStringLiteral("XLS")},
        {QStringLiteral("csv"), QStringLiteral("XLS")},
        {QStringLiteral("ods"), QStringLiteral("XLS")},
        {QStringLiteral("jpg"), QStringLiteral("IMG")},
        {QStringLiteral("jpeg"), QStringLiteral("IMG")},
        {QStringLiteral("png"), QStringLiteral("IMG")},
        {QStringLiteral("heic"), QStringLiteral("IMG")},
        {QStringLiteral("mp3"), QStringLiteral("ÁUD")},
        {QStringLiteral("m4a"), QStringLiteral("ÁUD")},
        {QStringLiteral("ogg"), QStringLiteral("ÁUD")},
        {QStringLiteral("opus"), QStringLiteral("ÁUD")},
        {QStringLiteral("wav"), QStringLiteral("ÁUD")},
        {QStringLiteral("mp4"), QStringLiteral("VÍD")},
        {QStringLiteral("mov"), QStringLiteral("VÍD")},
    };
    static const auto colors = QHash<QString, QColor>{
        {QStringLiteral("PDF"), 0xB3261E},
        {QStringLiteral("DOC"), 0x1F5AA6},
        {QStringLiteral("XLS"), 0x1E6B3C},
        {QStringLiteral("IMG"), 0x6B4A9E},
        {QStringLiteral("ÁUD"), 0x8A5A00},
        {QStringLiteral("VÍD"), 0x8A5A00},
    };
    static constexpr auto maximumLabelLength = 4;

    const auto suffix = QFileInfo(fileName).suffix().toLower();
    const auto label = labels.value(suffix, suffix.toUpper().left(maximumLabelLength));
    return {label, colors.value(label, QColor{0x4A5B6E})};
}

class SeparatorLine : public QWidget
{
public:
    explicit SeparatorLine(QWidget *parent)
        : QWidget(parent)
    {
        setFixedHeight(1);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter{this}.fillRect(rect(), colorsFor(this).line);
    }
};

}

class TrayPanel::TextLine : public QWidget
{
public:
    TextLine(const int pixelSize, const QFont::Weight weight, const int height, QWidget *parent)
        : QWidget(parent)
    {
        setFont(fontOfSize(this, pixelSize, weight));
        setFixedHeight(height);
    }

    void setText(const QString &text)
    {
        _text = text;
        setAccessibleName(text);
        setToolTip(fontMetrics().horizontalAdvance(text) > width() ? text : QString{});
        update();
    }

    void setColorRole(QColor Colors::*color)
    {
        _color = color;
        update();
    }

    void setAlignment(const Qt::Alignment alignment)
    {
        _alignment = alignment;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        auto painter = QPainter{this};
        painter.setPen(colorsFor(this).*_color);
        painter.drawText(rect(), _alignment, fontMetrics().elidedText(_text, Qt::ElideRight, width()));
    }

private:
    QString _text;
    QColor Colors::*_color = &Colors::secondary;
    Qt::Alignment _alignment = Qt::AlignLeft | Qt::AlignVCenter;
};

class TrayPanel::ActionButton : public QAbstractButton
{
public:
    enum class Look {
        Action, //!< A symbol above a short label.
        Alert, //!< A full-width line on a highlighted background.
        Pill, //!< A filled button.
    };

    ActionButton(const Look look, const QString &text, const Glyph glyph, QWidget *parent)
        : QAbstractButton(parent)
        , _look(look)
        , _glyph(glyph)
    {
        setText(text);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::TabFocus);
        setSizePolicy(look == Look::Pill ? QSizePolicy::Fixed : QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFont(fontOfSize(this, look == Look::Action ? smallFontSize : statusFontSize, look == Look::Pill ? QFont::DemiBold : QFont::Normal));
        switch (look) {
        case Look::Action:
            setFixedHeight(actionHeight);
            break;
        case Look::Alert:
            setFixedHeight(alertHeight);
            break;
        case Look::Pill:
            setFixedHeight(pillHeight);
            break;
        }
    }

    void setGlyph(const Glyph glyph)
    {
        _glyph = glyph;
        update();
    }

    [[nodiscard]] QSize sizeHint() const override
    {
        return {fontMetrics().horizontalAdvance(text()) + 2 * sideMargin, height()};
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto &colors = colorsFor(this);
        auto painter = QPainter{this};
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        const auto highlighted = isEnabled() && (underMouse() || isDown());

        switch (_look) {
        case Look::Action: {
            constexpr auto glyphTop = 9;
            constexpr auto labelTop = glyphTop + glyphSize + 5;
            if (highlighted) {
                painter.setBrush(colors.hover);
                painter.drawRoundedRect(rect(), 6, 6);
            }
            painter.setOpacity(isEnabled() ? 1.0 : 0.45);
            drawGlyph(painter, _glyph, {(width() - glyphSize) / 2.0, glyphTop}, colors.title);
            painter.setPen(colors.text);
            painter.drawText(QRect{0, labelTop, width(), fileDetailHeight}, Qt::AlignCenter, text());
            break;
        }
        case Look::Alert: {
            const auto openText = QStringLiteral("Ver");
            const auto openWidth = fontMetrics().horizontalAdvance(openText);
            painter.fillRect(rect(), colors.alertBackground);
            painter.setPen(colors.attention);
            const auto content = rect().adjusted(sideMargin, 0, -sideMargin, 0);
            painter.drawText(content, Qt::AlignVCenter | Qt::AlignRight, openText);
            painter.setPen(colors.text);
            painter.drawText(content, Qt::AlignVCenter | Qt::AlignLeft,
                fontMetrics().elidedText(text(), Qt::ElideRight, content.width() - openWidth - badgeSpacing));
            break;
        }
        case Look::Pill:
            painter.setBrush(highlighted ? QColor{0xE6B700} : QColor{0xFFCB05});
            painter.drawRoundedRect(rect(), 6, 6);
            painter.setPen(QColor{0x00274C});
            painter.drawText(rect(), Qt::AlignCenter, text());
            break;
        }

        if (hasFocus()) {
            drawFocusFrame(painter, this);
        }
    }

    void enterEvent(QEnterEvent *) override
    {
        update();
    }

    void leaveEvent(QEvent *) override
    {
        update();
    }

private:
    Look _look;
    Glyph _glyph;
};

class TrayPanel::FileRow : public QAbstractButton
{
public:
    FileRow(TrayPanel *panel, QWidget *parent)
        : QAbstractButton(parent)
        , _panel(panel)
    {
        setFixedHeight(fileRowHeight);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        setFocusPolicy(Qt::TabFocus);
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        connect(this, &QAbstractButton::clicked, this, [this] {
            if (_placePressed || _file.kind == RecentFile::Kind::Deleted) {
                Q_EMIT _panel->openPlaceRequested(_file.place().path);
            } else {
                Q_EMIT _panel->openFileRequested(_file.path());
            }
            _placePressed = false;
        });
    }

    void setFile(const RecentFile &file)
    {
        _file = file;
        _when = RecentFile::elapsedText(file.when, QDateTime::currentDateTime());
        setText(QStringLiteral("%1, %2 %3, %4").arg(file.fileName(), file.verb(), file.place().name, _when));
        setToolTip(QStringLiteral("%1\n%2").arg(file.fileName(), file.relativePath.section(QLatin1Char('/'), 0, -2)).trimmed());
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        const auto &colors = colorsFor(this);
        auto painter = QPainter{this};
        painter.setRenderHint(QPainter::Antialiasing);
        if (underMouse() || isDown()) {
            painter.fillRect(rect(), colors.hover);
        }

        const auto badge = badgeFor(_file.fileName());
        const auto badgeRect = QRectF(sideMargin + 0.5, (height() - badgeHeight) / 2.0, badgeWidth - 1, badgeHeight - 1);
        auto paper = QPainterPath{};
        paper.addRoundedRect(badgeRect, 4, 4);
        painter.fillPath(paper, colors.paper);
        painter.save();
        painter.setClipPath(paper);
        const auto labelRect = QRectF{badgeRect.left(), badgeRect.bottom() - badgeLabelHeight, badgeRect.width(), badgeLabelHeight};
        painter.fillRect(labelRect, badge.color);
        painter.restore();
        painter.setPen(colors.border);
        painter.drawPath(paper);
        painter.setPen(Qt::white);
        painter.setFont(fontOfSize(this, badgeFontSize, QFont::Bold));
        painter.drawText(labelRect, Qt::AlignCenter, badge.label);

        const auto left = textLeft();
        const auto textWidth = width() - left - sideMargin;
        painter.setFont(fontOfSize(this, fileFontSize));
        painter.setPen(_file.kind == RecentFile::Kind::Deleted ? colors.secondary : colors.text);
        painter.drawText(QRect{left, fileRowPadding, textWidth, fileNameHeight}, Qt::AlignVCenter | Qt::AlignLeft,
            painter.fontMetrics().elidedText(_file.fileName(), Qt::ElideMiddle, textWidth));

        painter.setFont(fontOfSize(this, smallFontSize));
        painter.setPen(colors.secondary);
        painter.drawText(QRect{left, detailTop(), textWidth, fileDetailHeight}, Qt::AlignVCenter | Qt::AlignLeft, _file.verb());
        painter.drawText(QRect{left, detailTop() + fileDetailHeight, textWidth, fileDetailHeight}, Qt::AlignVCenter | Qt::AlignLeft, _when);

        auto placeFont = fontOfSize(this, smallFontSize);
        placeFont.setUnderline(_placeHovered && underMouse());
        painter.setFont(placeFont);
        painter.setPen(colors.link);
        const auto place = placeRect();
        painter.drawText(place, Qt::AlignVCenter | Qt::AlignLeft,
            painter.fontMetrics().elidedText(_file.place().name, Qt::ElideRight, place.width()));

        if (hasFocus()) {
            drawFocusFrame(painter, this);
        }
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        const auto hovered = placeRect().contains(event->position().toPoint());
        if (hovered != _placeHovered) {
            _placeHovered = hovered;
            update();
        }
        QAbstractButton::mouseMoveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        _placePressed = placeRect().contains(event->position().toPoint());
        QAbstractButton::mousePressEvent(event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        _placePressed = false;
        QAbstractButton::keyPressEvent(event);
    }

    void enterEvent(QEnterEvent *) override
    {
        update();
    }

    void leaveEvent(QEvent *) override
    {
        _placeHovered = false;
        update();
    }

private:
    [[nodiscard]] static constexpr int textLeft()
    {
        return sideMargin + badgeWidth + badgeSpacing;
    }

    [[nodiscard]] static constexpr int detailTop()
    {
        return fileRowPadding + fileNameHeight;
    }

    /** @brief Where the name of the folder is, with a little space around it. */
    [[nodiscard]] QRect placeRect() const
    {
        const auto metrics = QFontMetrics{fontOfSize(this, smallFontSize)};
        const auto left = textLeft() + metrics.horizontalAdvance(_file.verb() + QLatin1Char(' '));
        const auto nameWidth = metrics.horizontalAdvance(_file.place().name) + 1;
        return {left, detailTop(), qMin(nameWidth, width() - left - sideMargin), fileDetailHeight};
    }

    TrayPanel *_panel;
    RecentFile _file;
    QString _when;
    bool _placeHovered = false;
    bool _placePressed = false;
};

TrayPanel::TrayPanel(const QString &title, const QIcon &logo, QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(title);
    setFocusPolicy(Qt::StrongFocus);

    const auto card = new QVBoxLayout(this);
    card->setContentsMargins(shadowWidth + 1, shadowWidth + 1, shadowWidth + 1, shadowWidth + 1);
    card->setSpacing(0);

    const auto header = new QHBoxLayout;
    header->setContentsMargins(sideMargin, sideMargin, sideMargin, sideMargin);
    header->setSpacing(shadowWidth);
    const auto logoLabel = new QLabel(this);
    logoLabel->setPixmap(logo.pixmap(logoSize));
    logoLabel->setFixedSize(logoSize, logoSize);
    header->addWidget(logoLabel);
    const auto texts = new QVBoxLayout;
    texts->setContentsMargins({});
    texts->setSpacing(0);
    const auto titleLine = new TextLine(titleFontSize, QFont::DemiBold, 22, this);
    titleLine->setColorRole(&Colors::title);
    titleLine->setText(title);
    _status = new TextLine(statusFontSize, QFont::Normal, 18, this);
    texts->addWidget(titleLine);
    texts->addWidget(_status);
    header->addLayout(texts, 1);
    _reconnect = new ActionButton(ActionButton::Look::Pill, {}, Glyph::None, this);
    connect(_reconnect, &QAbstractButton::clicked, this, &TrayPanel::reconnectRequested);
    header->addWidget(_reconnect);
    card->addLayout(header);
    card->addWidget(new SeparatorLine(this));

    _alert = new ActionButton(ActionButton::Look::Alert, {}, Glyph::None, this);
    connect(_alert, &QAbstractButton::clicked, this, &TrayPanel::openAlertRequested);
    card->addWidget(_alert);

    _list = new QScrollArea(this);
    _list->setFrameShape(QFrame::NoFrame);
    _list->setWidgetResizable(true);
    _list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _list->setFocusPolicy(Qt::NoFocus);
    _list->verticalScrollBar()->setSingleStep(fileRowHeight / 2);
    const auto files = new QWidget;
    const auto rows = new QVBoxLayout(files);
    rows->setContentsMargins({});
    rows->setSpacing(0);
    for (auto i = 0; i < maximumFiles; ++i) {
        const auto row = new FileRow(this, files);
        _rows.append(row);
        rows->addWidget(row);
    }
    rows->addStretch();
    _list->setWidget(files);
    // The card is painted by the panel, and the bar follows its colors.
    _list->viewport()->setAutoFillBackground(false);
    files->setAutoFillBackground(false);
    card->addWidget(_list);
    _noFiles = new TextLine(statusFontSize, QFont::Normal, fileRowHeight, this);
    _noFiles->setAlignment(Qt::AlignCenter);
    _noFiles->setText(QStringLiteral("Os últimos arquivos sincronizados aparecem aqui."));
    card->addWidget(_noFiles);

    card->addWidget(new SeparatorLine(this));
    const auto actions = new QHBoxLayout;
    actions->setContentsMargins(6, 6, 6, 6);
    actions->setSpacing(0);
    _openFolder = new ActionButton(ActionButton::Look::Action, QStringLiteral("Abrir pasta"), Glyph::Folder, this);
    const auto openServer = new ActionButton(ActionButton::Look::Action, QStringLiteral("Abrir o Hub"), Glyph::External, this);
    const auto openTrash = new ActionButton(ActionButton::Look::Action, QStringLiteral("Lixeira"), Glyph::Trash, this);
    _syncControl = new ActionButton(ActionButton::Look::Action, QStringLiteral("Pausar"), Glyph::Pause, this);
    const auto settings = new ActionButton(ActionButton::Look::Action, QStringLiteral("Ajustes"), Glyph::Settings, this);
    for (const auto button : {_openFolder, openServer, openTrash, _syncControl, settings}) {
        actions->addWidget(button, 1);
    }
    card->addLayout(actions);

    connect(_openFolder, &QAbstractButton::clicked, this, &TrayPanel::openFolderRequested);
    connect(openServer, &QAbstractButton::clicked, this, &TrayPanel::openServerRequested);
    connect(openTrash, &QAbstractButton::clicked, this, &TrayPanel::openTrashRequested);
    connect(_syncControl, &QAbstractButton::clicked, this, [this] {
        Q_EMIT pauseRequested(_syncControlAction == TrayPanelState::SyncControl::Pause);
    });
    connect(settings, &QAbstractButton::clicked, this, &TrayPanel::openSettingsRequested);

    setState({});
}

void TrayPanel::setState(const TrayPanelState &state)
{
    switch (state.status) {
    case TrayPanelState::Status::Ok:
        _status->setColorRole(&Colors::ok);
        break;
    case TrayPanelState::Status::Syncing:
        _status->setColorRole(&Colors::link);
        break;
    case TrayPanelState::Status::Attention:
        _status->setColorRole(&Colors::attention);
        break;
    case TrayPanelState::Status::Error:
        _status->setColorRole(&Colors::error);
        break;
    case TrayPanelState::Status::Inactive:
        _status->setColorRole(&Colors::secondary);
        break;
    }
    _status->setText(state.statusText);

    _reconnect->setText(state.reconnectText);
    _reconnect->setVisible(!state.reconnectText.isEmpty());
    _alert->setText(state.alertText);
    _alert->setVisible(!state.alertText.isEmpty());

    _openFolder->setEnabled(state.hasLocalFolder);
    _syncControlAction = state.syncControl;
    const auto resumes = state.syncControl == TrayPanelState::SyncControl::Resume;
    _syncControl->setEnabled(state.syncControl != TrayPanelState::SyncControl::Unavailable);
    _syncControl->setText(resumes ? QStringLiteral("Retomar") : QStringLiteral("Pausar"));
    _syncControl->setGlyph(resumes ? Glyph::Play : Glyph::Pause);

    setFiles(state.files);
    fitContents();
}

void TrayPanel::setFiles(const QList<RecentFile> &files)
{
    // The file under a pressed button must not change before the button is released.
    if (std::any_of(_rows.cbegin(), _rows.cend(), [](const FileRow *row) { return row->isDown(); })) {
        return;
    }
    for (auto i = 0; i < _rows.size(); ++i) {
        const auto row = _rows.at(i);
        const auto hasFile = i < files.size();
        if (hasFile) {
            row->setFile(files.at(i));
        }
        row->setVisible(hasFile);
    }
    _noFiles->setVisible(files.isEmpty());
    _list->setVisible(!files.isEmpty());

    const auto &colors = colorsFor(this);
    _list->verticalScrollBar()->setStyleSheet(QStringLiteral("QScrollBar:vertical { background: transparent; width: 10px; margin: 2px 2px 2px 0; }"
                                                             "QScrollBar::handle:vertical { background: %1; border-radius: 4px; min-height: 32px; }"
                                                             "QScrollBar::handle:vertical:hover { background: %2; }"
                                                             "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }"
                                                             "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }")
                                                  .arg(colors.border.name(), colors.secondary.name()));
}

void TrayPanel::fitContents()
{
    const auto shownFiles = static_cast<int>(std::count_if(_rows.cbegin(), _rows.cend(), [](const FileRow *row) { return !row->isHidden(); }));
    _list->setFixedHeight(0);
    layout()->activate();
    const auto otherHeight = layout()->totalSizeHint().height();
    const auto available = screen()->availableGeometry().height() - screenMargin - otherHeight;
    _list->setFixedHeight(qMin(shownFiles * fileRowHeight, qBound(smallestListHeight, available, listHeight)));
    layout()->activate();
    setFixedSize(cardWidth + 2 * shadowWidth, layout()->totalSizeHint().height());
}

bool TrayPanel::event(QEvent *event)
{
    if (event->type() == QEvent::WindowDeactivate && isVisible()) {
        if (_shown.isValid() && _shown.elapsed() < std::chrono::milliseconds{focusGracePeriod}.count()) {
            QTimer::singleShot(focusGracePeriod, this, [this] {
                if (isVisible() && !isActiveWindow()) {
                    raise();
                    activateWindow();
                }
            });
        } else {
            close();
        }
    }
    return QWidget::event(event);
}

void TrayPanel::showEvent(QShowEvent *event)
{
    // Without this the first file would look selected.
    setFocus();
    _shown.start();
    QWidget::showEvent(event);
}

void TrayPanel::closeEvent(QCloseEvent *event)
{
    QWidget::closeEvent(event);
    if (event->isAccepted()) {
        Q_EMIT closed();
    }
}

void TrayPanel::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void TrayPanel::paintEvent(QPaintEvent *)
{
    constexpr auto shadowOpacity = 0.022;

    const auto &colors = colorsFor(this);
    const auto cardRect = QRectF{rect()}.adjusted(shadowWidth, shadowWidth, -shadowWidth, -shadowWidth);
    auto painter = QPainter{this};
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor::fromRgbF(0, 0, 0, shadowOpacity));
    for (auto spread = 1; spread < shadowWidth; spread += 2) {
        painter.drawRoundedRect(cardRect.adjusted(-spread, -spread + 2, spread, spread), cardRadius + spread, cardRadius + spread);
    }
    painter.setBrush(colors.card);
    painter.setPen(colors.border);
    painter.drawRoundedRect(cardRect.adjusted(0.5, 0.5, -0.5, -0.5), cardRadius, cardRadius);
}

}
