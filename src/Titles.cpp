#include "Titles.h"

#include <QRegularExpression>

namespace Titles {

namespace {

// GoodTools marks dumps with short bracketed codes. The ones a player
// might care about become words; "[!]" (a verified dump) is the normal
// case and says nothing worth showing.
QString goodToolsTag(const QString& code)
{
    static const QRegularExpression translation(
        QStringLiteral("\\AT[+-]([A-Za-z]{2,3})"));
    static const QRegularExpression numbered(
        QStringLiteral("\\A([abfhopt])[0-9]*\\z"));
    if (code == QLatin1String("!"))
        return {};
    const auto t = translation.match(code);
    if (t.hasMatch())
        return QStringLiteral("Translated (%1)").arg(t.captured(1));
    const auto n = numbered.match(code);
    if (n.hasMatch()) {
        switch (n.captured(1).at(0).toLatin1()) {
        case 'a': return QStringLiteral("Alternate");
        case 'b': return QStringLiteral("Bad dump");
        case 'f': return QStringLiteral("Fixed");
        case 'h': return QStringLiteral("Hack");
        case 'o': return QStringLiteral("Overdump");
        case 'p': return QStringLiteral("Pirate");
        case 't': return QStringLiteral("Trainer");
        }
    }
    // Hack codes carry a suffix ("h1C", "hIR"); a bare "h" with
    // letters after it is still a hack.
    if (code.size() <= 4 && code.startsWith(QLatin1Char('h'))
        && code.mid(1).contains(QRegularExpression(QStringLiteral("\\A[0-9A-Za-z]*\\z"))))
        return QStringLiteral("Hack");
    return code;
}

QString moveArticle(const QString& title)
{
    // "Legend of Zelda, The" and "Legend of Zelda, The - A Link to the
    // Past" both read as they would on the box.
    static const QRegularExpression trailing(QStringLiteral(
        "\\A(.+?), (The|A|An|Le|La|Les|Die|Der|Das|El|Il)((?: - |: ).*)?\\z"));
    const auto m = trailing.match(title);
    if (!m.hasMatch())
        return title;
    return m.captured(2) + QLatin1Char(' ') + m.captured(1) + m.captured(3);
}

QString withoutArticle(const QString& title)
{
    static const QRegularExpression leading(QStringLiteral("\\A(?:The|A|An) (?=\\S)"));
    QString out = title;
    out.remove(leading);
    return out;
}

} // namespace

Clean fromFileName(const QString& baseName)
{
    QString name = baseName;
    // Some sets use underscores for every space; a title that has real
    // spaces keeps its underscores, which may be part of the name.
    if (!name.contains(QLatin1Char(' ')) && name.contains(QLatin1Char('_')))
        name.replace(QLatin1Char('_'), QLatin1Char(' '));

    static const QRegularExpression group(QStringLiteral("\\(([^()]*)\\)|\\[([^\\[\\]]*)\\]"));
    Clean out;
    QString title;
    qsizetype end = 0;
    auto groups = group.globalMatch(name);
    while (groups.hasNext()) {
        const auto m = groups.next();
        title += name.mid(end, m.capturedStart() - end);
        end = m.capturedEnd();
        const bool bracket = m.capturedStart(2) >= 0;
        const QString inner = (bracket ? m.captured(2) : m.captured(1)).trimmed();
        const QString tag = bracket ? goodToolsTag(inner) : inner;
        if (!tag.isEmpty() && !out.tags.contains(tag))
            out.tags.append(tag);
    }
    title += name.mid(end);
    title = title.simplified();
    // A name that was nothing but tags, or ends up as punctuation, is
    // better shown as it was on disk.
    if (title.isEmpty() || !title.contains(QRegularExpression(QStringLiteral("[\\p{L}\\p{N}]")))) {
        out.title = baseName;
        out.sortTitle = baseName;
        out.tags.clear();
        return out;
    }
    while (title.endsWith(QLatin1String(" -")) || title.endsWith(QLatin1Char(',')))
        title = title.chopped(title.endsWith(QLatin1Char(',')) ? 1 : 2).trimmed();

    out.title = moveArticle(title);
    out.sortTitle = withoutArticle(out.title);
    return out;
}

QString thumbnailName(const QString& baseName)
{
    QString out = baseName;
    for (const QChar c : QStringLiteral("&*/:`<>?\\|\""))
        out.replace(c, QLatin1Char('_'));
    return out;
}

} // namespace Titles
