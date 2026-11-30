#pragma once

#include <QQuickPaintedItem>
#include <QString>
#include <QStringList>
#include <QVariantMap>

class QPainter;

// A printable recipe card: what to make, when, and a row per thing to add,
// each with a box to tick off at the bench.
struct Card {
    QString title;
    QString subtitle;
    QStringList headers;
    QList<QStringList> rows;
    QStringList notes;

    static Card fromVariant(const QVariantMap &map);
    QVariantMap toVariant() const;
};

// One A5 page, in points. A long series continues on the next page rather than
// dropping rows. The preview, the PDF and the SVG all paint through
// paintCard(), so what's on screen is what prints.
constexpr double cardWidth = 419.53;
constexpr double cardHeight = 595.28;

int cardPageCount(const Card &card);
// Paints every page, stacked vertically. PDF writing starts a new page instead.
void paintCard(QPainter &painter, const Card &card);
void paintCardPage(QPainter &painter, const Card &card, int page);
bool writeCardPdf(const QString &path, const Card &card, QString *error);
bool writeCardSvg(const QString &path, const Card &card, QString *error);

class CardView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QVariantMap card READ card WRITE setCard NOTIFY cardChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY cardChanged)

public:
    explicit CardView(QQuickItem *parent = nullptr);

    QVariantMap card() const { return m_card; }
    int pageCount() const { return m_pages; }
    void setCard(const QVariantMap &card);
    void paint(QPainter *painter) override;

signals:
    void cardChanged();

private:
    QVariantMap m_card;
    int m_pages = 1;
};
