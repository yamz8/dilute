#include "card.h"

#include <QBuffer>
#include <QCoreApplication>
#include <algorithm>
#include <cmath>
#include <QFontMetricsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QSvgGenerator>
#include <QTextOption>

#include "recipefile.h"

Card Card::fromVariant(const QVariantMap &map) {
    Card card;
    card.title = map.value("title").toString();
    card.subtitle = map.value("subtitle").toString();
    card.headers = map.value("headers").toStringList();
    for (const auto &row : map.value("rows").toList())
        card.rows << row.toStringList();
    card.notes = map.value("notes").toStringList();
    return card;
}

QVariantMap Card::toVariant() const {
    QVariantList list;
    for (const auto &row : rows)
        list << row;
    return {{"title", title}, {"subtitle", subtitle}, {"headers", headers}, {"rows", list}, {"notes", notes}};
}

namespace {
QFont font(double size, bool bold = false) {
    QFont f(QStringLiteral("sans-serif"));
    f.setPixelSize(qRound(size));
    f.setBold(bold);
    return f;
}
} // namespace

struct Page {
    int rowStart = 0;
    int rowCount = 0;
    bool notes = false;
    bool continued = false;
};

struct Layout {
    double margin = 34;
    double contentWidth = 0;
    double tableTop = 0;
    double rowMin = 16;
    double rowMax = 26;
    double notesHeight = 0;
    double continuedHeight = 0;
    QList<double> widths;
    QList<Page> pages;
};

QString tr(const char *text) { return QCoreApplication::translate("dilute", text); }

double wrappedHeight(const QStringList &lines, const QFont &text, double width) {
    if (lines.isEmpty())
        return 0;
    QFontMetricsF metrics(text);
    double height = 14;
    for (const auto &line : lines) {
        const int rows = std::max(1, static_cast<int>(std::ceil(metrics.horizontalAdvance(line) / width)));
        height += rows * (metrics.height() + 2) + 4;
    }
    return height;
}

Layout layoutCard(const Card &card) {
    Layout layout;
    layout.contentWidth = cardWidth - 2 * layout.margin;
    const QFont title = font(20, true), small = font(10), header = font(9, true);
    layout.tableTop = layout.margin + QFontMetricsF(title).height() + 4 + QFontMetricsF(small).height() + 14 +
                      QFontMetricsF(header).height() + 6;

    const int columns = std::max<int>(1, card.headers.size());
    const QFont body = font(11), strong = font(11, true);
    layout.widths = QList<double>(columns, 0);
    const double boxColumn = 24;
    for (int c = 1; c < columns; ++c) {
        layout.widths[c] = QFontMetricsF(header).horizontalAdvance(card.headers.value(c)) + 14;
        for (const auto &row : card.rows)
            layout.widths[c] = std::max(layout.widths[c], QFontMetricsF(c == columns - 1 ? strong : body)
                                                              .horizontalAdvance(row.value(c)) + 14);
    }
    double others = 0;
    for (int c = 1; c < columns; ++c)
        others += layout.widths[c];
    const double available = layout.contentWidth - boxColumn;
    const double firstMinimum = available * 0.3;
    if (others > available - firstMinimum)
        for (int c = 1; c < columns; ++c)
            layout.widths[c] *= (available - firstMinimum) / others;
    layout.widths[0] = available - std::min(others, available - firstMinimum);

    layout.notesHeight = wrappedHeight(card.notes, font(10), layout.contentWidth);
    layout.continuedHeight = wrappedHeight({tr("Continued on the next page")}, font(10), layout.contentWidth);
    const double footer = layout.margin + 22;
    const double room = cardHeight - footer - layout.tableTop;
    const int withNotes = std::max(0, static_cast<int>((room - layout.notesHeight) / layout.rowMin));
    const int withContinued = std::max(1, static_cast<int>((room - layout.continuedHeight) / layout.rowMin));

    // The last page keeps the notes. Earlier pages say the series continues,
    // so a long card never drops a tube or the discard instruction.
    int index = 0;
    int remaining = card.rows.size();
    if (withNotes < 1 && !card.notes.isEmpty()) {
        while (remaining > 0) {
            const int count = std::min(withContinued, remaining);
            layout.pages << Page{index, count, false, true};
            index += count;
            remaining -= count;
        }
        layout.pages << Page{index, 0, true, false};
        return layout;
    }
    while (remaining > withNotes) {
        const int count = std::max(1, std::min(withContinued, remaining - withNotes));
        layout.pages << Page{index, count, false, true};
        index += count;
        remaining -= count;
    }
    layout.pages << Page{index, remaining, true, false};
    return layout;
}

int cardPageCount(const Card &card) { return std::max(1, static_cast<int>(layoutCard(card).pages.size())); }

void paintCardPage(QPainter &painter, const Card &card, int pageIndex) {
    const Layout layout = layoutCard(card);
    const Page page = layout.pages.value(pageIndex);
    const QColor ink(20, 20, 24), muted(110, 110, 118), rule(200, 200, 206);
    const double margin = layout.margin;
    const double width = layout.contentWidth;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::TextAntialiasing);
    painter.fillRect(QRectF(0, 0, cardWidth, cardHeight), Qt::white);

    double y = margin;
    painter.setPen(ink);
    painter.setFont(font(20, true));
    const QFontMetricsF titleMetrics(painter.font());
    painter.drawText(QRectF(margin, y, width, titleMetrics.height()), Qt::AlignLeft | Qt::AlignVCenter,
                     titleMetrics.elidedText(card.title, Qt::ElideRight, width));
    y += titleMetrics.height() + 4;
    painter.setPen(muted);
    painter.setFont(font(10));
    const QFontMetricsF small(painter.font());
    QString subtitle = card.subtitle;
    if (layout.pages.size() > 1)
        subtitle += QStringLiteral("  ·  %1/%2").arg(pageIndex + 1).arg(layout.pages.size());
    painter.drawText(QRectF(margin, y, width, small.height()), Qt::AlignLeft | Qt::AlignVCenter,
                     small.elidedText(subtitle, Qt::ElideRight, width));
    y += small.height() + 14;

    const double box = 11, boxColumn = 24;
    const int columns = std::max<int>(1, card.headers.size());
    const QFont body = font(11), header = font(9, true), strong = font(11, true);
    auto columnX = [&](int c) {
        double x = margin + boxColumn;
        for (int i = 0; i < c; ++i)
            x += layout.widths.value(i);
        return x;
    };
    auto align = [&](int c) { return (c == 0 ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter; };

    painter.setFont(header);
    painter.setPen(muted);
    const double headerHeight = QFontMetricsF(header).height() + 6;
    for (int c = 0; c < columns; ++c)
        painter.drawText(QRectF(columnX(c), y, layout.widths.value(c) - (c ? 0 : 8), headerHeight), align(c),
                         card.headers.value(c).toUpper());
    y += headerHeight;
    painter.setPen(QPen(rule, 0.8));
    painter.drawLine(QPointF(margin, y), QPointF(margin + width, y));

    const double reserved = (page.notes ? layout.notesHeight : 0) + (page.continued ? layout.continuedHeight : 0);
    const double room = cardHeight - margin - 22 - reserved - y;
    const double rowHeight = page.rowCount == 0 ? layout.rowMax
                                                 : std::clamp(room / page.rowCount, layout.rowMin, layout.rowMax);
    for (int i = 0; i < page.rowCount; ++i) {
        const QStringList row = card.rows.value(page.rowStart + i);
        painter.setPen(QPen(ink, 0.9));
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRectF(margin + 1, y + (rowHeight - box) / 2, box, box));
        for (int c = 0; c < columns; ++c) {
            painter.setFont(c == columns - 1 && c > 0 ? strong : body);
            painter.setPen(c == 0 || c == columns - 1 ? ink : muted);
            const QFontMetricsF metrics(painter.font());
            const double w = layout.widths.value(c) - (c ? 0 : 8);
            painter.drawText(QRectF(columnX(c), y, w, rowHeight), align(c),
                             metrics.elidedText(row.value(c), Qt::ElideRight, w));
        }
        y += rowHeight;
        painter.setPen(QPen(rule, 0.5));
        painter.drawLine(QPointF(margin, y), QPointF(margin + width, y));
    }

    QTextOption wrap;
    wrap.setWrapMode(QTextOption::WordWrap);
    painter.setFont(font(10));
    painter.setPen(ink);
    y += 14;
    const QStringList lines = page.continued ? QStringList{tr("Continued on the next page")} : card.notes;
    for (const auto &note : lines) {
        QFontMetricsF metrics(painter.font());
        const int rows = std::max(1, static_cast<int>(std::ceil(metrics.horizontalAdvance(note) / width)));
        const double height = rows * (metrics.height() + 2);
        if (y + height > cardHeight - margin - 16)
            break;
        painter.drawText(QRectF(margin, y, width, height), note, wrap);
        y += height + 4;
    }

    painter.setFont(font(8));
    painter.setPen(muted);
    painter.drawText(QRectF(margin, cardHeight - margin - 10, width, 12), Qt::AlignRight | Qt::AlignVCenter,
                     QStringLiteral("dilute"));
    painter.restore();
}

void paintCard(QPainter &painter, const Card &card) {
    const int pages = cardPageCount(card);
    for (int page = 0; page < pages; ++page) {
        painter.save();
        painter.translate(0, page * cardHeight);
        paintCardPage(painter, card, page);
        painter.restore();
    }
}

bool writeCardPdf(const QString &path, const Card &card, QString *error) {
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    {
        // 72 dpi, so one device pixel is one point and the card's
        // coordinates land on the page unscaled.
        QPdfWriter pdf(&buffer);
        pdf.setPageSize(QPageSize(QPageSize::A5));
        pdf.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Point);
        pdf.setResolution(72);
        pdf.setTitle(card.title);
        pdf.setCreator(QStringLiteral("dilute"));
        QPainter painter(&pdf);
        if (!painter.isActive()) {
            if (error)
                *error = QCoreApplication::translate("dilute", "Couldn't draw the PDF");
            return false;
        }
        const int pages = cardPageCount(card);
        for (int page = 0; page < pages; ++page) {
            if (page > 0)
                pdf.newPage();
            paintCardPage(painter, card, page);
        }
    }
    return writeAtomically(path, data, error);
}

bool writeCardSvg(const QString &path, const Card &card, QString *error) {
    QByteArray data;
    QBuffer buffer(&data);
    buffer.open(QIODevice::WriteOnly);
    {
        const int pages = cardPageCount(card);
        QSvgGenerator svg;
        svg.setOutputDevice(&buffer);
        svg.setSize(QSize(qRound(cardWidth), qRound(cardHeight * pages)));
        svg.setViewBox(QRectF(0, 0, cardWidth, cardHeight * pages));
        svg.setResolution(72);
        svg.setTitle(card.title);
        QPainter painter(&svg);
        paintCard(painter, card);
    }
    return writeAtomically(path, data, error);
}

CardView::CardView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
}

void CardView::setCard(const QVariantMap &card) {
    if (card == m_card)
        return;
    m_card = card;
    m_pages = cardPageCount(Card::fromVariant(card));
    emit cardChanged();
    update();
}

void CardView::paint(QPainter *painter) {
    // Every page, scaled to the width. The sheet scrolls if there is more than one.
    const double scale = width() > 0 ? width() / cardWidth : 1;
    painter->save();
    painter->scale(scale, scale);
    paintCard(*painter, Card::fromVariant(m_card));
    painter->restore();
}
