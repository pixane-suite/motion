#include "ligne_commande.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>

namespace motion {

namespace {

QString trm(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

const Composition *trouverComposition(const Projet &p, const QString &nom)
{
    if (nom.isEmpty())
        return p.composition(p.active) ? p.composition(p.active) : (p.compositions.isEmpty() ? nullptr : &p.compositions.first());
    for (const Composition &c : p.compositions)
        if (c.id == nom)
            return &c;
    for (const Composition &c : p.compositions)
        if (c.nom.compare(nom, Qt::CaseInsensitive) == 0)
            return &c;
    return nullptr;
}

// une valeur publiée : texte et couleur gardés tels quels, les autres lus comme des nombres (« 100 » ou « 960,540 »)
QJsonValue valeurPubliee(const Composition &c, const QString &nom, const QString &texte)
{
    for (const Publiee &pb : c.publiees)
        if (pb.nom == nom && pb.chemin != QLatin1String("texte") && pb.chemin != QLatin1String("couleur")) {
            QJsonArray a;
            for (const QString &x : texte.split(QRegularExpression(QStringLiteral("[;\\s]+|,(?=\\s*-?\\d)")), Qt::SkipEmptyParts)) {
                bool ok = false;
                const double v = QString(x).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
                if (ok)
                    a.append(v);
            }
            return a;
        }
    return texte;
}

// suite d'images : le nom du premier fichier se termine par des chiffres (nom_00000.png)
QString nomSuite(const QString &fichier, const FormatExport &f)
{
    if (f.genre != GenreExport::Images)
        return fichier;
    const QFileInfo fi(fichier);
    if (fi.completeBaseName().contains(QRegularExpression(QStringLiteral("\\d+$"))))
        return fichier;
    return QDir(fi.path()).filePath(fi.completeBaseName() + QStringLiteral("_00000.") + f.extension);
}

QString sansCaracteresInterdits(QString s)
{
    s.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    return s.trimmed();
}

} // namespace

QString formatDepuisExtension(const QString &fichier)
{
    const QString ext = QFileInfo(fichier).suffix().toLower();
    if (ext.isEmpty())
        return {};
    // les suites d'images d'abord pour png, jpg, tif… ; sinon le premier format du catalogue (le plus courant)
    for (const FormatExport &f : formatsExport())
        if (f.genre == GenreExport::Images && f.extension == ext)
            return f.id;
    if (ext == QLatin1String("jpeg"))
        return QStringLiteral("seq_jpg");
    if (ext == QLatin1String("tiff"))
        return QStringLiteral("seq_tiff");
    for (const FormatExport &f : formatsExport())
        if (f.extension == ext)
            return f.id;
    return {};
}

OptionsRendu lireOptions(const QStringList &args)
{
    OptionsRendu o;
    auto nombre = [&](int &i, const QString &nom, double &v) {
        if (i + 1 >= args.size()) {
            o.erreur = trm(N_("Il manque la valeur après %1.")).arg(nom);
            return;
        }
        bool ok = false;
        v = QString(args[++i]).replace(QLatin1Char(','), QLatin1Char('.')).toDouble(&ok);
        if (!ok)
            o.erreur = trm(N_("Nombre attendu après %1 : %2")).arg(nom, args[i]);
    };
    auto texte = [&](int &i, const QString &nom, QString &v) {
        if (i + 1 >= args.size())
            o.erreur = trm(N_("Il manque la valeur après %1.")).arg(nom);
        else
            v = args[++i];
    };
    for (int i = 0; i < args.size() && o.erreur.isEmpty(); ++i) {
        const QString a = args[i];
        if (a == QLatin1String("--aide") || a == QLatin1String("--help") || a == QLatin1String("-h") || a == QLatin1String("/?")) {
            o.action = OptionsRendu::Action::Aide;
        } else if (a == QLatin1String("--formats")) {
            o.action = OptionsRendu::Action::Formats;
        } else if (a == QLatin1String("--compositions")) {
            o.action = OptionsRendu::Action::Compositions;
        } else if (a == QLatin1String("-o") || a == QLatin1String("--sortie") || a == QLatin1String("--output")) {
            texte(i, a, o.sortie);
        } else if (a == QLatin1String("-f") || a == QLatin1String("--format")) {
            texte(i, a, o.format);
        } else if (a == QLatin1String("-c") || a == QLatin1String("--composition")) {
            texte(i, a, o.composition);
        } else if (a == QLatin1String("--tableau") || a == QLatin1String("--csv")) {
            texte(i, a, o.tableau);
        } else if (a == QLatin1String("--debut") || a == QLatin1String("--start")) {
            nombre(i, a, o.debut);
        } else if (a == QLatin1String("--fin") || a == QLatin1String("--end")) {
            nombre(i, a, o.fin);
        } else if (a == QLatin1String("--echelle") || a == QLatin1String("--scale")) {
            nombre(i, a, o.echelle);
        } else if (a == QLatin1String("--duree") || a == QLatin1String("--duration")) {
            nombre(i, a, o.duree);
        } else if (a == QLatin1String("--qualite") || a == QLatin1String("--quality")) {
            double q = 80;
            nombre(i, a, q);
            o.qualite = std::clamp(int(q), 0, 100);
        } else if (a == QLatin1String("--sans-son") || a == QLatin1String("--no-audio")) {
            o.son = false;
        } else if (a == QLatin1String("--opaque")) {
            o.alpha = false;
        } else if (a == QLatin1String("--silencieux") || a == QLatin1String("--quiet")) {
            o.silencieux = true;
        } else if (a == QLatin1String("--valeur") || a == QLatin1String("--value")) {
            QString v;
            texte(i, a, v);
            const int eg = v.indexOf(QLatin1Char('='));
            if (eg <= 0)
                o.erreur = trm(N_("--valeur attend « Nom=valeur » : %1")).arg(v);
            else
                o.valeurs.append({v.left(eg).trimmed(), v.mid(eg + 1)});
        } else if (a.startsWith(QLatin1Char('-')) && a.size() > 1) {
            o.erreur = trm(N_("Option inconnue : %1 (--aide pour la liste)")).arg(a);
        } else if (o.projet.isEmpty()) {
            o.projet = a;
        } else if (o.sortie.isEmpty()) {
            o.sortie = a;
        } else {
            o.erreur = trm(N_("Argument en trop : %1")).arg(a);
        }
    }
    if (o.erreur.isEmpty() && o.action != OptionsRendu::Action::Aide && o.action != OptionsRendu::Action::Formats) {
        if (o.projet.isEmpty())
            o.erreur = trm(N_("Indiquez le projet (.pixmot) à rendre (--aide pour l'usage)."));
        else if (o.action == OptionsRendu::Action::Rendre && o.sortie.isEmpty())
            o.erreur = trm(N_("Indiquez le fichier de sortie (-o fichier.mp4)."));
    }
    return o;
}

QVector<ReglagesExport> preparerRendus(const OptionsRendu &o, const Projet &p, QString *erreur)
{
    auto echec = [&](const QString &e) {
        if (erreur)
            *erreur = e;
        return QVector<ReglagesExport>();
    };
    const Composition *c = trouverComposition(p, o.composition);
    if (!c)
        return echec(o.composition.isEmpty() ? trm(N_("Ce projet ne contient aucune composition."))
                                             : trm(N_("Composition introuvable : %1 (--compositions pour la liste)")).arg(o.composition));
    QString format = o.format.isEmpty() ? formatDepuisExtension(o.sortie) : o.format;
    const FormatExport *f = formatExport(format);
    if (!f)
        return echec(o.format.isEmpty() ? trm(N_("Format inconnu pour « %1 » : ajoutez --format (--formats pour la liste).")).arg(QFileInfo(o.sortie).fileName())
                                        : trm(N_("Format inconnu : %1 (--formats pour la liste)")).arg(o.format));
    ReglagesExport base;
    base.format = f->id;
    base.composition = c->id;
    base.debut = std::max(0.0, o.debut);
    base.fin = o.fin;
    base.echelle = std::clamp(o.echelle, 0.05, 8.0);
    base.qualite = o.qualite;
    base.son = o.son;
    base.alpha = o.alpha;
    base.duree = o.duree;
    QStringList noms;
    for (const Publiee &pb : c->publiees)
        noms << pb.nom;
    for (const auto &[nom, v] : o.valeurs) {
        if (!noms.contains(nom))
            return echec(trm(N_("Valeur publiée inconnue : %1 (connues : %2)")).arg(nom, noms.isEmpty() ? trm(N_("aucune")) : noms.join(QStringLiteral(", "))));
        base.reglages[nom] = valeurPubliee(*c, nom, v);
    }
    // sortie : chemin absolu ; l'extension du format si elle manque
    QFileInfo fs(o.sortie);
    QString sortie = fs.absoluteFilePath();
    if (fs.suffix().isEmpty())
        sortie += QLatin1Char('.') + f->extension;
    if (o.tableau.isEmpty()) {
        base.fichier = nomSuite(sortie, *f);
        return {base};
    }
    QStringList colonnes;
    QVector<QStringList> lignes;
    QString e;
    if (!lireCsv(o.tableau, colonnes, lignes, &e))
        return echec(trm(N_("Tableau illisible : %1")).arg(e));
    const int colFichier = [&] {
        for (int j = 0; j < colonnes.size(); ++j)
            if (QStringList{QStringLiteral("fichier"), QStringLiteral("file"), QStringLiteral("sortie"), QStringLiteral("output")}
                    .contains(colonnes[j].trimmed().toLower()))
                return j;
        return -1;
    }();
    QStringList inconnues;
    for (int j = 0; j < colonnes.size(); ++j)
        if (j != colFichier && !noms.contains(colonnes[j].trimmed()))
            inconnues << colonnes[j];
    if (!inconnues.isEmpty())
        return echec(trm(N_("Colonnes du tableau sans valeur publiée du même nom : %1 (connues : %2)"))
                         .arg(inconnues.join(QStringLiteral(", ")), noms.isEmpty() ? trm(N_("aucune")) : noms.join(QStringLiteral(", "))));
    QVector<ReglagesExport> rendus;
    const QFileInfo fo(sortie);
    for (int n = 0; n < lignes.size(); ++n) {
        ReglagesExport r = base;
        for (int j = 0; j < colonnes.size() && j < lignes[n].size(); ++j)
            if (j != colFichier && !lignes[n][j].isEmpty())
                r.reglages[colonnes[j].trimmed()] = valeurPubliee(*c, colonnes[j].trimmed(), lignes[n][j]);
        QString nom = colFichier >= 0 && colFichier < lignes[n].size() ? sansCaracteresInterdits(lignes[n][colFichier]) : QString();
        if (nom.isEmpty())                   // nom_001, nom_002… (suite d'images : nom_001_00000.png)
            nom = fo.completeBaseName() + QStringLiteral("_%1").arg(n + 1, 3, 10, QLatin1Char('0')) +
                  (f->genre == GenreExport::Images ? QStringLiteral("_00000") : QString());
        if (QFileInfo(nom).suffix().isEmpty() || QFileInfo(nom).suffix().toLower() != f->extension)
            nom += QLatin1Char('.') + f->extension;
        r.fichier = nomSuite(QDir(fo.path()).filePath(nom), *f);
        rendus.append(r);
    }
    if (rendus.isEmpty())
        return echec(trm(N_("Le tableau n'a aucune ligne.")));
    return rendus;
}

QString texteAide()
{
    return trm(N_(
        "Pixane Motion : rendu en ligne de commande\n"
        "\n"
        "  pixane-motion-export <projet.pixmot> -o <sortie> [options]\n"
        "\n"
        "  -o, --sortie <fichier>      fichier à écrire ; le format suit l'extension (.mp4, .mov, .webm, .gif,\n"
        "                              .png = suite d'images, .exr, .tif, .wav…)\n"
        "  -f, --format <id>           format précis (--formats pour la liste), ex. mov_prores_4444\n"
        "  -c, --composition <nom>     composition à rendre (sinon celle ouverte à l'enregistrement)\n"
        "      --debut <s>, --fin <s>  morceau à rendre, en secondes\n"
        "      --duree <s>             durée voulue (le milieu s'étire, début et fin protégés gardés)\n"
        "      --echelle <x>           taille (0.5 = moitié, 2 = double)\n"
        "      --qualite <0-100>       qualité (80 par défaut)\n"
        "      --sans-son              sans le son\n"
        "      --opaque                sans transparence\n"
        "      --valeur \"Nom=valeur\"   change une valeur publiée (texte, couleur #rrggbb, nombres « 960,540 »)\n"
        "      --tableau <fichier.csv> un rendu par ligne ; colonnes = valeurs publiées, colonne « fichier » = nom\n"
        "      --compositions          liste les compositions du projet et leurs valeurs publiées\n"
        "      --formats               liste les formats\n"
        "      --silencieux            sans l'avancement\n"
        "\n"
        "Code de sortie : 0 réussi, 1 échec du rendu, 2 erreur dans la commande.\n"));
}

QString texteFormats()
{
    QString s;
    QString famille;
    for (const FormatExport &f : formatsExport()) {
        if (famille != QLatin1String(f.famille)) {
            famille = QLatin1String(f.famille);
            s += QStringLiteral("\n%1\n").arg(trm(f.famille));
        }
        s += QStringLiteral("  %1  .%2  %3\n").arg(f.id, -20).arg(f.extension, -6).arg(trm(f.nom));
    }
    return s.mid(1);
}

QString texteCompositions(const Projet &p)
{
    QString s;
    for (const Composition &c : p.compositions) {
        s += QStringLiteral("%1%2  (%3 × %4, %5 i/s, %6 s)\n")
                 .arg(c.id == p.active ? QStringLiteral("* ") : QStringLiteral("  "), c.nom)
                 .arg(c.largeur)
                 .arg(c.hauteur)
                 .arg(c.ips)
                 .arg(c.duree);
        for (const Publiee &pb : c.publiees)
            s += QStringLiteral("      --valeur \"%1=…\"  (%2)\n").arg(pb.nom, pb.chemin);
    }
    return s;
}

} // namespace motion
