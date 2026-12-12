#include "Check.h"
#include "Launcher.h"
#include "Scanner.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

namespace {

void row(QTextStream& out, const QString& label, const QString& value)
{
    out << "    " << label.leftJustified(10) << ' ' << value << '\n';
}

} // namespace

int checkLibrary(const QString& configPath, QTextStream& out)
{
    out << "Checking " << QDir::toNativeSeparators(configPath) << "\n\n";

    QJsonObject library;
    QString error;
    if (!scanLibrary(configPath, library, error)) {
        out << "  Problem: " << error << '\n';
        return 1;
    }

    const QJsonArray collections = library.value("collections").toArray();
    const QJsonArray games = library.value("games").toArray();
    if (collections.isEmpty()) {
        out << "  Problem: the systems array is empty. Add a console to start your shelf.\n";
        return 1;
    }

    // The first game of each system stands in for the rest: they share
    // one emulator command.
    QHash<QString, QJsonObject> sample;
    for (const QJsonValue& value : games) {
        const QJsonObject game = value.toObject();
        const QString system = game.value("collection").toString();
        if (!sample.contains(system))
            sample.insert(system, game);
    }

    static const QRegularExpression placeholder(QStringLiteral("\\{file\\.[a-z]+\\}"));
    int problems = 0, warnings = 0;
    for (const QJsonValue& value : collections) {
        const QJsonObject system = value.toObject();
        const QString id = system.value("shortname").toString();
        const int count = system.value("count").toInt();
        const int covers = system.value("covers").toInt();
        const QString program = system.value("program").toString();

        out << "  " << system.value("name").toString() << " (" << id << ")\n";
        row(out, QStringLiteral("Folder"), QDir::toNativeSeparators(system.value("directory").toString()));
        if (count == 0) {
            ++warnings;
            row(out, QStringLiteral("Games"), QStringLiteral("none found — check the folder and the extensions"));
        } else {
            row(out, QStringLiteral("Games"), QString::number(count));
            row(out, QStringLiteral("Covers"), QStringLiteral("%1 of %2 found automatically").arg(covers).arg(count));
        }

        if (program.isEmpty()) {
            row(out, QStringLiteral("Emulator"), QStringLiteral("none — games can be browsed but not played"));
            out << '\n';
            continue;
        }
        const QString resolved = resolveProgram(program);
        if (resolved.isEmpty()) {
            ++problems;
            row(out, QStringLiteral("Emulator"), QStringLiteral("PROBLEM: cannot find %1 on PATH or at that path").arg(program));
        } else {
            row(out, QStringLiteral("Emulator"), resolved == program ? program
                 : QStringLiteral("%1 → %2").arg(program, resolved));
        }

        // An absolute path among the arguments is almost always a core,
        // BIOS or config file; the example's placeholder core is the
        // classic first-run mistake.
        const QJsonArray arguments = sample.value(id).value("launchArguments").toArray();
        for (const QJsonValue& argument : arguments) {
            const QString text = argument.toString();
            if (!QDir::isAbsolutePath(text) || text.contains(placeholder))
                continue;
            if (!QFileInfo::exists(text)) {
                ++problems;
                row(out, QString(), QStringLiteral("PROBLEM: argument path does not exist: %1").arg(text));
            }
        }
        out << '\n';
    }

    const qsizetype consoles = collections.size();
    if (problems == 0 && warnings == 0)
        out << "Ready: " << consoles << (consoles == 1 ? " console, " : " consoles, ")
            << games.size() << (games.size() == 1 ? " game.\n" : " games.\n");
    else
        out << problems << (problems == 1 ? " problem, " : " problems, ")
            << warnings << (warnings == 1 ? " warning.\n" : " warnings.\n");
    return problems == 0 ? 0 : 1;
}
