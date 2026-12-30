#include "pilote_assistant.h"

#include "agencement.h"
#include "animations_pretes.h"
#include "prereglages.h"
#include "document.h"
#include "dossiers.h"
#include "effets.h"
#include "fenetre.h"
#include "file_export.h"
#include "journal_bord.h"
#include "langue.h"
#include "exportation.h"
#include "pastille_couleur.h"
#include "scripts.h"

#include <QApplication>
#include <QBuffer>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

using namespace motion;
using assistant::Reponse;

namespace {

QJsonObject schema(const QJsonObject &proprietes, const QStringList &requis = {})
{
    QJsonObject s{{"type", "object"}, {"properties", proprietes}};
    if (!requis.isEmpty())
        s.insert("required", QJsonArray::fromStringList(requis));
    return s;
}
QJsonObject nombre(const QString &d) { return {{"type", "number"}, {"description", d}}; }
QJsonObject texte(const QString &d) { return {{"type", "string"}, {"description", d}}; }
QJsonObject booleen(const QString &d) { return {{"type", "boolean"}, {"description", d}}; }
QJsonObject liste(const QString &d) { return {{"type", "array"}, {"items", QJsonObject{{"type", "string"}}}, {"description", d}}; }
QJsonObject choix(const QStringList &l, const QString &d)
{
    return {{"type", "string"}, {"enum", QJsonArray::fromStringList(l)}, {"description", d}};
}
QJsonObject valeur(const QString &d)
{
    return {{"description", d}, {"anyOf", QJsonArray{QJsonObject{{"type", "number"}}, QJsonObject{{"type", "array"}, {"items", QJsonObject{{"type", "number"}}}}}}};
}

QString json(const QJsonObject &o) { return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Indented)); }

// une valeur JSON écrite dans un script (texte entre guillemets, caractères spéciaux protégés)
QString js(const QJsonValue &v)
{
    const QByteArray t = QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(t.mid(1, t.size() - 2));
}

const char *typeCalque(Genre g)
{
    switch (g) {
    case Genre::Couleur: return "solid";
    case Genre::Texte: return "text";
    case Genre::Forme: return "shape";
    case Genre::Nul: return "null";
    case Genre::Image: return "image";
    case Genre::Video: return "video";
    case Genre::Son: return "audio";
    case Genre::Composition: return "composition";
    case Genre::Camera: return "camera";
    case Genre::Lumiere: return "light";
    case Genre::Dessin: return "drawing";
    case Genre::Modele: return "3d_model";
    default: return "other";
    }
}

QJsonArray tableau(const QVector<double> &v)
{
    QJsonArray a;
    for (double x : v)
        a << x;
    return a;
}

const QStringList BORDS = {"left", "center_x", "right", "top", "center_y", "bottom"};
const QStringList AJUSTER = {"fit", "fill", "stretch"};

} // namespace

PiloteAssistant::PiloteAssistant(Fenetre *f) : QObject(f), m_f(f)
{
    m_dock = new QDockWidget(tr("CHANGEMENTS DE L'ASSISTANT"), f);
    m_dock->setObjectName("dock_assistant");
    auto *w = new QWidget(m_dock);
    auto *l = new QVBoxLayout(w);
    m_etat = new QLabel(w);
    m_etat->setWordWrap(true);
    m_etat->setObjectName("discret");
    m_liste = new QListWidget(w);
    m_garder = new QPushButton(tr("Garder"), w);
    m_garder->setToolTip(tr("Garde tous les changements de l'assistant (Ctrl+Z annule toujours le dernier)"));
    m_refuser = new QPushButton(tr("Tout refuser"), w);
    m_refuser->setToolTip(tr("Remet le projet comme il était avant le premier changement de l'assistant (Ctrl+Z rétablit les changements refusés)"));
    auto *boutons = new QHBoxLayout;
    boutons->addWidget(m_garder);
    boutons->addWidget(m_refuser);
    boutons->addStretch(1);
    l->addWidget(m_etat);
    l->addWidget(m_liste, 1);
    l->addLayout(boutons);
    m_dock->setWidget(w);
    f->addDockWidget(Qt::RightDockWidgetArea, m_dock);
    m_dock->hide();
    connect(m_garder, &QPushButton::clicked, this, &PiloteAssistant::finirSession);
    connect(m_refuser, &QPushButton::clicked, this, [this] {
        const Projet p = m_point;
        m_f->document()->modifier(tr("Refuser les changements de l'assistant"), [&](Projet &q) { q = p; });
        m_f->document()->choisir({});
        emit m_f->document()->compositionChange();
        m_f->statusBar()->showMessage(tr("Projet remis comme avant l'assistant (Ctrl+Z pour retrouver ses changements)."), 8000);
        finirSession();
    });
    // un autre projet est ouvert : « Tout refuser » y remettrait l'ancien
    connect(f->document(), &Document::compositionChange, this, [this] {
        if (m_session && m_f->document()->historique.count() == 0)
            finirSession();
    });
    finirSession();
    creerOutils();
    majAssistant();
}

void PiloteAssistant::finirSession()
{
    m_session = false;
    m_point = {};
    m_liste->clear();
    m_garder->setEnabled(false);
    m_refuser->setEnabled(false);
    m_etat->setText(tr("Aucun changement en attente. Le prochain changement de l'assistant prendra un nouveau point de restauration."));
}

void PiloteAssistant::majAssistant()
{
    JB_INFO("assistant : %s", assistant::actif() ? "activé" : "désactivé (Préférences > Intelligence artificielle)");
    if (!assistant::actif()) {
        if (m_serveur)
            m_serveur->arreter();
        majPastille();
        return;
    }
    if (!m_serveur) {
        m_serveur = new assistant::Serveur(this);
        m_serveur->outils = m_outils;
        m_serveur->instructions = QStringLiteral(
            "You are controlling Pixane Motion, a motion graphics and compositing program open on the user's computer. Times are "
            "in seconds, positions in pixels of the composition (0,0 = top left), scale, opacity in percent, rotation in degrees. "
            "Call read_project first to get the layers and their ids (the first layer of the list is in front), and read_layer to "
            "see the properties of one layer. A property written at a time (set_property with time on an animated property, or "
            "add_keyframe) makes a keyframe. Always check your work with view_frame, at several times for an animation. For many "
            "changes at once use run_script: it is one single undo step and nothing is changed if it fails. Every change is in the "
            "undo history (Ctrl+Z) and listed in the panel \"Changements de l'assistant\", where the user can keep or refuse them "
            "all. Files must be given as full Windows paths. Never change or delete the user's original files. Answer the user in "
            "their language.");
        m_serveur->executer = [this](const QString &nom, const QJsonObject &a) { return executer(nom, a); };
        connect(m_serveur, &assistant::Serveur::presence, this, [this](int n) {
            if (n > 0) {
                m_probleme.clear();
                if (!m_connexion.isValid())
                    m_connexion = QTime::currentTime();
            } else {
                m_connexion = QTime();
            }
            majPastille();
        });
        connect(m_serveur, &assistant::Serveur::refuse, this, [this] {
            m_probleme = tr("Une demande a été refusée (clé fausse) : relancez l'assistant.");
            majPastille();
        });
        connect(m_serveur, &assistant::Serveur::connecte, this, [this](const QString &client) {
            m_client = assistant::nomClient(client);
            m_connexion = QTime::currentTime();
            m_f->statusBar()->showMessage(tr("Un assistant IA est connecté à Pixane Motion (%1).").arg(m_client), 8000);
            majPastille();
        });
    }
    m_probleme.clear();
    if (!m_serveur->demarrer()) {
        m_probleme = tr("L'assistant IA ne peut pas être branché : aucun port libre sur cet ordinateur.");
        m_f->statusBar()->showMessage(m_probleme, 8000);
    }
    majPastille();
}

void PiloteAssistant::majPastille()
{
    if (!m_pastille) {
        m_pastille = new QLabel(m_f);
        m_pastille->setObjectName("pastille_etat");
        m_f->statusBar()->insertPermanentWidget(0, m_pastille);
    }
    m_pastille->setVisible(assistant::actif());
    if (!assistant::actif())
        return;
    const QString heure = QStringLiteral("HH:mm");
    const bool present = m_serveur && m_serveur->presents() > 0;
    if (present)
        m_attente = QTime();
    const bool attente = !present && m_attente.isValid() && m_attente.secsTo(QTime::currentTime()) < 90;
    if (!m_probleme.isEmpty() && !present) {
        m_pastille->setText(tr("Assistant IA : problème"));
        m_pastille->setToolTip(m_probleme);
        pastille::colorer(m_pastille, pastille::Etat::Rouge);
    } else if (present) {
        m_pastille->setText(tr("Assistant IA connecté : %1").arg(m_client.isEmpty() ? tr("assistant") : m_client));
        m_pastille->setToolTip((m_connexion.isValid() ? tr("Connecté à %1.").arg(m_connexion.toString(heure)) : QString())
                               + (m_action.isValid() ? QStringLiteral(" ") + tr("Dernière action à %1.").arg(m_action.toString(heure)) : QString())
                               + QStringLiteral("\n") + tr("Ses changements sont dans le panneau « Changements de l'assistant » (Garder / Tout refuser)."));
        pastille::colorer(m_pastille, pastille::Etat::Vert);
    } else if (attente) {
        m_pastille->setText(tr("Assistant IA : connexion…"));
        m_pastille->setToolTip(tr("Claude Code démarre et se branche à Pixane Motion."));
        pastille::colorer(m_pastille, pastille::Etat::Orange, true);
        QTimer::singleShot(91000, this, [this] { majPastille(); }); // plus orange après 90 s
    } else {
        m_pastille->setText(tr("Assistant IA : non connecté"));
        m_pastille->setToolTip(tr("Pixane Motion est prêt à être piloté : ouvrez Claude Code (menu Scripts) ou votre assistant. "
                                  "Un assistant déjà ouvert se rebranche à sa prochaine demande."));
        pastille::colorer(m_pastille, pastille::Etat::Gris);
    }
}

void PiloteAssistant::ouvrirClaudeCode()
{
    if (!assistant::actif()) {
        assistant::setActif(true); // la case des Préférences, qui reste modifiable
        majAssistant();
    }
    const assistant::Branchement b = assistant::ouvrirClaudeCode(assistant::dossierClaudeCode());
    if (b.ok) {
        m_attente = QTime::currentTime();
        majPastille();
        m_f->statusBar()->showMessage(tr("Claude Code s'ouvre, déjà branché à Pixane Motion : décrivez-lui l'animation voulue."), 10000);
        return;
    }
    QMessageBox boite(QMessageBox::Warning, tr("Ouvrir Claude Code"), b.message, QMessageBox::Close, m_f);
    QPushButton *installer = nullptr;
    if (assistant::trouverClaudeCode().isEmpty()) {
        boite.setInformativeText(tr("Claude Code est l'assistant IA d'Anthropic (compte Claude nécessaire). Après son installation, "
                                    "revenez ici : rien d'autre à régler."));
        installer = boite.addButton(tr("Page d'installation de Claude Code"), QMessageBox::ActionRole);
    }
    boite.exec();
    if (installer && boite.clickedButton() == installer)
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://claude.com/claude-code")));
}

QString PiloteAssistant::lireProjet(double t) const
{
    const Document *d = m_f->document();
    const Projet &p = d->projet;
    QJsonArray comps, calques, medias;
    for (const Composition &c : p.compositions)
        comps << QJsonObject{{"id", c.id}, {"name", c.nom}, {"width", c.largeur}, {"height", c.hauteur}, {"fps", c.ips},
                             {"duration", c.duree}, {"open", c.id == p.active}};
    for (const Media &m : p.medias)
        medias << QJsonObject{{"file", m.fichier}, {"name", m.nom}, {"width", m.largeur}, {"height", m.hauteur}, {"duration", m.duree},
                              {"missing", !QFileInfo::exists(m.fichier)}};
    if (const Composition *c = d->comp())
        for (const Calque &k : c->calques) {
            QJsonObject o{{"id", k.id}, {"name", k.nom}, {"type", QLatin1String(typeCalque(k.genre))}, {"in", k.entree}, {"out", k.sortie},
                          {"visible", k.visible}, {"locked", k.verrou}};
            if (k.genre == Genre::Texte)
                o["text"] = k.texte;
            if (!k.fichier.isEmpty())
                o["file"] = k.fichier;
            if (!k.parent.isEmpty())
                o["parent"] = k.parent;
            const QRectF r = placeCalque(const_cast<Document *>(d)->rendu, p, *c, k, t);
            if (!r.isEmpty())
                o["bounds"] = QJsonArray{std::round(r.x()), std::round(r.y()), std::round(r.width()), std::round(r.height())};
            QStringList anime, effets;
            for (const ValeurNommee &v : valeursNommees(const_cast<Calque &>(k)))
                if (!v.propriete->cles.isEmpty())
                    anime << v.chemin;
            for (const Effet &e : k.effets)
                effets << e.type;
            if (!anime.isEmpty())
                o["animated"] = QJsonArray::fromStringList(anime);
            if (!effets.isEmpty())
                o["effects"] = QJsonArray::fromStringList(effets);
            calques << o;
        }
    return json({{"file", d->chemin}, {"unsaved_changes", d->modifie()}, {"time", t},
                 {"selected", QJsonArray::fromStringList(d->choisis())}, {"compositions", comps}, {"layers", calques}, {"media", medias}});
}

void PiloteAssistant::creerOutils()
{
    const QJsonObject calque = texte("Layer id (from read_project) or its exact name");
    const QJsonObject calques = liste("Layer ids or names");
    const QJsonObject temps = nombre("Time in seconds");
    auto outil = [this](const char *nom, const QString &d, const QJsonObject &s, bool modifie) {
        m_outils << assistant::Outil{QLatin1String(nom), d, s, modifie};
    };
    outil("read_project", "The open project: compositions, layers of the open composition (front to back) with their bounds in pixels, media.",
          schema({{"time", nombre("Time for the bounds (default: the playhead)")}}), false);
    outil("read_layer", "Every property of a layer: path, value at the time, keyframes, plus its effects.",
          schema({{"layer", calque}, {"time", temps}}, {"layer"}), false);
    outil("view_frame", "See the open composition as an image at a time. Use it to check your work.",
          schema({{"time", temps}, {"max_size", nombre("Longest side in pixels (default 960, at most 1920)")}}), false);
    outil("list_effects", "All effects with their type and parameters (minimum, maximum).", schema({{"search", texte("Part of a name")}}), false);
    outil("list_animations", "Names of the ready-made animations (apply_animation).", schema({}), false);
    outil("add_layer", "Adds a layer in front of the others.",
          schema({{"type", choix({"text", "shape", "solid", "null", "camera"}, "Kind of layer")}, {"name", texte("Name (and text of a text layer)")},
                  {"text", texte("Text of a text layer")}, {"color", texte("#RRGGBB")}, {"position", valeur("[x, y] in pixels")},
                  {"in", nombre("Start (s)")}, {"out", nombre("End (s)")}}, {"type"}), true);
    outil("import_file", "Imports an image, video, sound, SVG, Lottie, PSD or 3D file (glTF, OBJ, STL, PLY, Gaussian Splatting .ply .splat .spz) as a layer (or only in the project panel).",
          schema({{"file", texte("Full Windows path")}, {"as_layer", booleen("Default true")}}, {"file"}), true);
    outil("replace_file", "Replaces the file of a media everywhere, keeping animations and effects.",
          schema({{"old_file", texte("File used now (see media)")}, {"new_file", texte("Full Windows path")}}, {"old_file", "new_file"}), true);
    outil("set_layer", "Changes a layer: name, text, color, font, visibility, in / out, parent.",
          schema({{"layer", calque}, {"name", texte("New name")}, {"text", texte("New text")}, {"color", texte("#RRGGBB")}, {"font", texte("Font family")},
                  {"visible", booleen("Shown")}, {"in", nombre("Start (s)")}, {"out", nombre("End (s)")}, {"parent", texte("Parent layer, empty: none")}},
                 {"layer"}), true);
    outil("set_property", "Sets a property (position, echelle, rotation, opacite, ancrage, effet0/…; see read_layer). If it is animated, makes a keyframe at the time.",
          schema({{"layer", calque}, {"property", texte("Path from read_layer")}, {"value", valeur("Number or [x, y]")}, {"time", temps}},
                 {"layer", "property", "value"}), true);
    outil("add_keyframe", "Adds a keyframe (animates the property).",
          schema({{"layer", calque}, {"property", texte("Path from read_layer")}, {"time", temps}, {"value", valeur("Number or [x, y]")},
                  {"easing", choix({"lineaire", "douce", "entree", "sortie", "rebond", "elastique", "maintien"}, "From the previous keyframe to this one")}},
                 {"layer", "property", "time", "value"}), true);
    outil("clear_keyframes", "Removes all keyframes of a property, keeping its present value.", schema({{"layer", calque}, {"property", texte("Path")}}, {"layer", "property"}), true);
    outil("add_effect", "Adds an effect (list_effects); its settings are then effetN/… properties.",
          schema({{"layer", calque}, {"effect", texte("Type or name")}}, {"layer", "effect"}), true);
    outil("remove_effect", "Removes an effect of a layer.", schema({{"layer", calque}, {"index", nombre("0 = first effect")}}, {"layer", "index"}), true);
    outil("list_presets", "Ready-made looks of the gallery (apply_preset): entrances, exits, transitions, color moods, title styles, animated backgrounds.", schema({}), false);
    outil("apply_preset", "Applies a preset of the gallery (list_presets). Transitions and backgrounds create their own layer; the others need layers.",
          schema({{"preset", texte("Its name or id")}, {"layers", calques}, {"time", temps}}, {"preset"}), true);
    outil("apply_animation", "Applies a ready-made animation (list_animations).",
          schema({{"layer", calque}, {"animation", texte("Its name")}, {"duration", nombre("Seconds (default 1)")}, {"time", temps}}, {"layer", "animation"}), true);
    outil("duplicate_layer", "Duplicates a layer.", schema({{"layer", calque}}, {"layer"}), true);
    outil("delete_layer", "Removes a layer from the composition (its file is not touched).", schema({{"layer", calque}}, {"layer"}), true);
    outil("move_in_time", "Moves a layer and its keyframes earlier or later.", schema({{"layer", calque}, {"seconds", nombre("Negative: earlier")}}, {"layer", "seconds"}), true);
    outil("order_layer", "Moves a layer in the stack.", schema({{"layer", calque}, {"index", nombre("0 = in front of all")}}, {"layer", "index"}), true);
    outil("align_layers", "Aligns layers on the composition, or between themselves.",
          schema({{"layers", calques}, {"edge", choix(BORDS, "Edge or center")}, {"between_layers", booleen("Default false")}, {"time", temps}}, {"layers", "edge"}), true);
    outil("distribute_layers", "Same space between three layers or more.",
          schema({{"layers", calques}, {"direction", choix({"horizontal", "vertical"}, "Direction")}, {"time", temps}}, {"layers", "direction"}), true);
    outil("fit_layers", "Fits layers to the composition.", schema({{"layers", calques}, {"mode", choix(AJUSTER, "How")}, {"time", temps}}, {"layers", "mode"}), true);
    outil("new_composition", "Creates a composition and opens it.",
          schema({{"name", texte("Name")}, {"width", nombre("Pixels")}, {"height", nombre("Pixels")}, {"fps", nombre("Images per second")}, {"duration", nombre("Seconds")}},
                 {"name"}), true);
    outil("set_composition", "Changes the open composition.",
          schema({{"name", texte("Name")}, {"width", nombre("Pixels")}, {"height", nombre("Pixels")}, {"fps", nombre("Images per second")}, {"duration", nombre("Seconds")},
                  {"background", texte("#RRGGBB, or transparent")}}), true);
    outil("open_composition", "Opens another composition of the project.", schema({{"composition", texte("Id or name")}}, {"composition"}), false);
    outil("run_script", "Runs a JavaScript program that changes the project in one undo step; nothing changes if it fails. Object motion: composition(), "
          "calques(), proprietes(id), valeur(id, prop, t), lire(id, field), poser(id, prop, value, t), cle(id, prop, t, value, easing), effacerCles(id, prop), "
          "regler(id, field, value) with nom / texte / couleur / visible / entree / sortie / debut / police / parent, nouveauCalque(kind, name) with couleur / "
          "texte / forme / nul / dessin / camera, dupliquer(id), supprimer(id), effet(id, type), animation(id, name, duration, t), comportement(id, name), "
          "decaler(id, seconds), choisir(ids), ecrire(text) to send text back, projetJson(), remplacerProjet(object).",
          schema({{"title", texte("Short description shown to the user")}, {"code", texte("JavaScript")}}, {"title", "code"}), true);
    outil("seek", "Moves the playhead.", schema({{"time", temps}}, {"time"}), false);
    outil("select_layers", "Selects layers so that the user sees them.", schema({{"layers", calques}}, {"layers"}), false);
    outil("undo", "Undoes your last change (never a change of the user).", schema({}), false);
    outil("redo", "Redoes your last undone change.", schema({}), false);
    outil("save_project", "Saves the project; file only for a new name (.pixmot).", schema({{"file", texte("Full Windows path")}}), false);
    outil("open_project", "Opens a .pixmot project (refused if the open one is not saved).", schema({{"file", texte("Full Windows path")}}, {"file"}), false);
    QStringList formats;
    for (const FormatExport &f : formatsExport())
        formats << f.id;
    outil("export", "Exports the open composition in the background (see export_status).",
          schema({{"file", texte("Full Windows path of a file that does not exist yet")}, {"format", choix(formats, "Default mp4_h264")},
                  {"start", nombre("Seconds")}, {"end", nombre("Seconds")}, {"quality", nombre("0 to 100, default 80")}}, {"file"}), false);
    outil("export_status", "State of the exports.", schema({}), false);
}

QString PiloteAssistant::jouer(const QString &nom, const QJsonObject &args)
{
    const Reponse r = executer(nom, args);
    return r.erreur ? r.texte : QString();
}

Reponse PiloteAssistant::executer(const QString &nom, const QJsonObject &args)
{
    const auto it = std::find_if(m_outils.cbegin(), m_outils.cend(), [&](const assistant::Outil &o) { return o.nom == nom; });
    if (it == m_outils.cend())
        return Reponse::echec(QStringLiteral("Unknown tool: ") + nom);
    for (const QJsonValue &r : it->schema["required"].toArray())
        if (!args.contains(r.toString()))
            return Reponse::echec(QStringLiteral("Missing argument: ") + r.toString());
    // une fenêtre de Pixane est ouverte (réglages, question) : elle se sert du projet tel qu'il est
    if (const QWidget *fen = QApplication::activeModalWidget(); fen && it->modifie)
        return Reponse::echec(QStringLiteral("A window is open in Pixane Motion: \"%1\". Nothing was done: ask the user to close it, then call this tool again.")
                                  .arg(fen->windowTitle()));
    Document *d = m_f->document();
    const Projet avant = d->projet;
    const int etapes = d->historique.index();
    d->finGeste();
    d->prefixe = tr("Assistant : ");    // chaque étape d'Annuler dit que c'est lui
    const Reponse r = outil(nom, args);
    d->prefixe.clear();
    d->finGeste();
    m_action = QTime::currentTime();
    JB_INFO("assistant : %s%s", qUtf8Printable(nom), r.erreur ? " (échec)" : "");
    if (it->modifie && d->historique.index() != etapes) {
        if (!m_session) {
            m_session = true;
            m_point = avant;
            m_garder->setEnabled(true);
            m_refuser->setEnabled(true);
            m_etat->setText(tr("Changements faits par l'assistant depuis %1 :").arg(m_action.toString(QStringLiteral("HH:mm"))));
            m_dock->show();
            m_dock->raise();
        }
        m_liste->addItem(d->historique.undoText().remove(tr("Assistant : ")));
        m_liste->scrollToBottom();
    }
    majPastille();
    return r;
}

Reponse PiloteAssistant::script(const QString &titre, const QString &code)
{
    Document *d = m_f->document();
    Projet copie = d->projet;
    const ResultatScript r = lancerScript(copie, code, d->temps(), d->choisis());
    if (!r.ok)
        return Reponse::echec(r.erreur + QStringLiteral("\nNothing was changed."));
    if (QJsonDocument(copie.versJson()) != QJsonDocument(d->projet.versJson()))
        d->modifier(titre, [&](Projet &p) { p = copie; });
    if (!r.choisis.isEmpty())
        d->choisir(r.choisis.first());
    return Reponse::ok(r.messages.isEmpty() ? QStringLiteral("Done.") : r.messages.join(QLatin1Char('\n')));
}

Reponse PiloteAssistant::outil(const QString &nom, const QJsonObject &a)
{
    Document *d = m_f->document();
    const QString pre = tr("Assistant : ");
    const Composition *c = d->comp();
    const double t = a.contains("time") ? a["time"].toDouble() : d->temps();
    auto trouver = [&](const QString &id) -> const Calque * {
        if (!d->comp())
            return nullptr;
        if (const Calque *k = std::as_const(*d->comp()).calque(id))
            return k;
        for (const Calque &k : std::as_const(*d->comp()).calques)
            if (k.nom == id)
                return &k;
        return nullptr;
    };
    auto inconnu = [](const QString &id) { return Reponse::echec(QStringLiteral("Unknown layer: %1. Call read_project.").arg(id)); };

    if (nom == "read_project")
        return Reponse::ok(lireProjet(t));
    if (nom == "list_animations") {
        QStringList l;
        for (const auto &x : animationsPretes())
            l << QString::fromUtf8(x.nom);
        return Reponse::ok(l.join(QLatin1Char('\n')));
    }
    if (nom == "list_presets") {
        QStringList l;
        for (const auto &x : prereglages())
            l << QStringLiteral("%1 = %2 (%3)").arg(x.id, QString::fromUtf8(x.nom), QString::fromUtf8(x.famille));
        return Reponse::ok(l.join(QLatin1Char('\n')));
    }
    if (nom == "list_effects") {
        QStringList l;
        const QString q = a["search"].toString();
        for (const DescriptionEffet &e : catalogueEffets()) {
            const QString n = QString::fromUtf8(e.nom);
            if (!q.isEmpty() && !n.contains(q, Qt::CaseInsensitive) && !e.type.contains(q, Qt::CaseInsensitive)
                && !langue::anglais().value(n).contains(q, Qt::CaseInsensitive))
                continue;
            QStringList ps;
            for (const DescriptionParam &p : e.params)
                ps << QStringLiteral("%1 (%2…%3)").arg(p.id).arg(p.min).arg(p.max);
            l << QStringLiteral("%1 = %2: %3").arg(e.type, n, ps.join(", "));
        }
        return Reponse::ok(l.isEmpty() ? QStringLiteral("No effect with this name.") : l.join(QLatin1Char('\n')));
    }
    if (nom == "save_project") {
        const QString f = a["file"].toString();
        if (f.isEmpty() && d->chemin.isEmpty())
            return Reponse::echec("This project was never saved: give a file name.");
        if (!f.isEmpty() && (!f.endsWith(QLatin1String(".pixmot"), Qt::CaseInsensitive) || QDir::isRelativePath(f)))
            return Reponse::echec("The file must be a full path ending with .pixmot.");
        if (!f.isEmpty() && QFileInfo::exists(f) && QFileInfo(f) != QFileInfo(d->chemin))
            return Reponse::echec("This file exists already: choose another name.");
        return m_f->enregistrerSous(f.isEmpty() ? d->chemin : f) ? Reponse::ok("Saved.") : Reponse::echec("Could not write the file.");
    }
    if (nom == "open_project") {
        const QString f = a["file"].toString();
        if (!QFileInfo::exists(f))
            return Reponse::echec("This file does not exist.");
        if (d->modifie())
            return Reponse::echec("The open project has unsaved changes: save it first, or ask the user.");
        QString e;
        Document essai;
        if (!essai.ouvrir(f, &e))
            return Reponse::echec(e);
        return m_f->ouvrirFichier(f) ? Reponse::ok("Opened. Call read_project.") : Reponse::echec("Could not open it.");
    }
    if (nom == "undo" || nom == "redo") {
        const bool undo = nom == "undo";
        const QString titre = undo ? d->historique.undoText() : d->historique.redoText();
        if (titre.isEmpty())
            return Reponse::echec("Nothing to do.");
        if (!titre.startsWith(pre))
            return Reponse::echec("The last change was made by the user, not by you: it is left alone.");
        undo ? d->historique.undo() : d->historique.redo();
        return Reponse::ok((undo ? QStringLiteral("Undone: ") : QStringLiteral("Redone: ")) + titre.mid(pre.size()));
    }
    if (nom == "export_status")
        return Reponse::ok(json({{"exports", m_f->fileExport()->etat()}}));
    if (nom == "new_composition") {
        Composition n;
        n.id = nouvelId("comp");
        n.nom = a["name"].toString();
        n.largeur = std::clamp(a["width"].toInt(1920), 16, 16384);
        n.hauteur = std::clamp(a["height"].toInt(1080), 16, 16384);
        n.ips = std::clamp(a["fps"].toDouble(n.ips), 1.0, 240.0);
        n.duree = std::clamp(a["duration"].toDouble(n.duree), 0.1, 36000.0);
        d->modifier(tr("nouvelle composition « %1 »").arg(n.nom), [&](Projet &p) {
            p.compositions << n;
            p.active = n.id;
        });
        d->choisir({});
        emit d->compositionChange();
        return Reponse::ok("Composition id: " + n.id);
    }
    if (nom == "open_composition") {
        const QString q = a["composition"].toString();
        for (const Composition &x : std::as_const(d->projet.compositions))
            if (x.id == q || x.nom == q) {
                d->projet.active = x.id;
                d->choisir({});
                emit d->compositionChange();
                emit d->change();
                return Reponse::ok("Opened.");
            }
        return Reponse::echec("Unknown composition: call read_project.");
    }
    if (nom == "import_file" || nom == "replace_file") {
        const QString f = QDir::fromNativeSeparators(a[nom == "import_file" ? "file" : "new_file"].toString());
        if (!QFileInfo(f).isFile() || QDir::isRelativePath(f))
            return Reponse::echec("This file does not exist (a full Windows path is needed).");
        if (nom == "replace_file") {
            const QString ancien = QDir::fromNativeSeparators(a["old_file"].toString());
            const bool la = std::any_of(d->projet.medias.cbegin(), d->projet.medias.cend(), [&](const Media &m) { return m.fichier == ancien; });
            if (!la)
                return Reponse::echec("old_file is not in the project: call read_project (media).");
            return m_f->remplacerPar(ancien, f) ? Reponse::ok("Replaced.") : Reponse::echec("Not possible with this file.");
        }
        static const QStringList speciaux = {"svg", "json", "lottie", "psd"};
        Media m;
        Genre g = Genre::Image;
        QString e;
        if (!speciaux.contains(QFileInfo(f).suffix().toLower()) && !Fenetre::lireMedia(f, m, g, &e))
            return Reponse::echec(e);
        const int n = d->historique.index();
        m_f->importerFichiers({f}, a["as_layer"].toBool(true));
        if (d->historique.index() == n)
            return Reponse::echec("Nothing was imported (perhaps already in the project).");
        return Reponse::ok(QStringLiteral("Imported. Selected layer: ") + d->choisi());
    }

    if (!c)
        return Reponse::echec("No composition is open: use new_composition.");
    if (nom == "view_frame") {
        const double cote = std::clamp(a["max_size"].toDouble(960), 64.0, 1920.0);
        const double e = std::min(1.0, cote / std::max(c->largeur, c->hauteur));
        const QImage i = d->rendu.image(d->projet, *c, t, e);
        QImage fond(i.size(), QImage::Format_RGB32);
        fond.fill(c->fond.alpha() ? c->fond : QColor(Qt::black));
        QPainter(&fond).drawImage(0, 0, i);
        Reponse r = Reponse::ok(QStringLiteral("Composition %1, %2 s, shown at %3 % of its size (%4 x %5).")
                                    .arg(c->nom).arg(t).arg(qRound(e * 100)).arg(c->largeur).arg(c->hauteur));
        QBuffer b(&r.png);
        b.open(QIODevice::WriteOnly);
        fond.save(&b, "PNG");
        return r;
    }
    if (nom == "read_layer") {
        const Calque *k = trouver(a["layer"].toString());
        if (!k)
            return inconnu(a["layer"].toString());
        QJsonArray ps;
        for (const ValeurNommee &v : valeursNommees(const_cast<Calque &>(*k))) {
            QJsonObject o{{"path", v.chemin}, {"name", v.nom}, {"value", tableau(v.propriete->a(t))}};
            QJsonArray cles;
            for (const ImageCle &x : v.propriete->cles)
                cles << QJsonObject{{"time", x.temps}, {"value", tableau(x.valeur)}};
            if (!cles.isEmpty())
                o["keyframes"] = cles;
            ps << o;
        }
        return Reponse::ok(json({{"id", k->id}, {"name", k->nom}, {"type", QLatin1String(typeCalque(k->genre))}, {"text", k->texte},
                                 {"color", k->couleur.name(QColor::HexArgb)}, {"font", k->police}, {"in", k->entree}, {"out", k->sortie},
                                 {"properties", ps}}));
    }
    if (nom == "seek") {
        d->allerA(t);
        return Reponse::ok(QStringLiteral("Playhead at %1 s.").arg(d->temps()));
    }
    if (nom == "export") {
        ReglagesExport r;
        r.fichier = QDir::fromNativeSeparators(a["file"].toString());
        r.format = a["format"].toString(r.format);
        const FormatExport *f = formatExport(r.format);
        if (!f)
            return Reponse::echec("Unknown format.");
        if (QDir::isRelativePath(r.fichier) || !QFileInfo(r.fichier).absoluteDir().exists())
            return Reponse::echec("The folder does not exist (a full Windows path is needed).");
        if (QFileInfo(r.fichier).suffix().compare(f->extension, Qt::CaseInsensitive))
            r.fichier += QLatin1Char('.') + f->extension;
        if (QFileInfo::exists(r.fichier))
            return Reponse::echec("This file exists already: choose another name.");
        r.composition = c->id;
        r.debut = std::max(0.0, a["start"].toDouble(0));
        r.fin = a.contains("end") ? a["end"].toDouble() : -1;
        r.qualite = std::clamp(a["quality"].toInt(80), 0, 100);
        m_f->fileExport()->demarrer(m_f->fileExport()->ajouter(d->projet, r));
        return Reponse::ok("Export started: " + r.fichier + ". Call export_status.");
    }
    if (nom == "set_composition") {
        d->modifier(tr("réglages de la composition"), [&](Projet &p) {
            Composition &x = *p.composition(p.active);
            x.nom = a["name"].toString(x.nom);
            x.largeur = std::clamp(a["width"].toInt(x.largeur), 16, 16384);
            x.hauteur = std::clamp(a["height"].toInt(x.hauteur), 16, 16384);
            x.ips = std::clamp(a["fps"].toDouble(x.ips), 1.0, 240.0);
            x.duree = std::clamp(a["duration"].toDouble(x.duree), 0.1, 36000.0);
            if (const QColor f(a["background"].toString()); f.isValid())
                x.fond = f;
        });
        emit d->compositionChange();
        return Reponse::ok("Done.");
    }
    if (nom == "run_script")
        return script(a["title"].toString(), a["code"].toString());

    // plusieurs calques
    if (a.contains("layers")) {
        QStringList ids, noms;
        for (const QJsonValue &v : a["layers"].toArray()) {
            const Calque *k = trouver(v.toString());
            if (!k)
                return inconnu(v.toString());
            ids << k->id;
            noms << k->nom;
        }
        if (ids.isEmpty())
            return Reponse::echec("No layer given.");
        if (nom == "select_layers") {
            d->choisir({});
            for (const QString &id : ids)
                d->choisir(id, true);
            return Reponse::ok("Selected.");
        }
        const QString quoi = noms.join(", ");
        if (nom == "align_layers") {
            const int b = int(BORDS.indexOf(a["edge"].toString()));
            if (b < 0)
                return Reponse::echec("Unknown edge.");
            d->modifier(tr("aligner %1").arg(quoi), [&](Projet &p) { alignerCalques(d->rendu, p, ids, Bord(b), a["between_layers"].toBool(), t); });
        } else if (nom == "distribute_layers") {
            if (ids.size() < 3)
                return Reponse::echec("Three layers at least are needed.");
            d->modifier(tr("répartir %1").arg(quoi), [&](Projet &p) { repartirCalques(d->rendu, p, ids, a["direction"].toString() != "vertical", t); });
        } else {
            const int m = int(AJUSTER.indexOf(a["mode"].toString()));
            if (m < 0)
                return Reponse::echec("Unknown mode.");
            d->modifier(tr("ajuster %1").arg(quoi), [&](Projet &p) { ajusterCalques(d->rendu, p, ids, Ajustement(m), t); });
        }
        return Reponse::ok("Done. Check with view_frame.");
    }

    // un calque : par les mêmes fonctions que les scripts
    QString id, n;
    if (nom != "add_layer") {
        const Calque *k = trouver(a["layer"].toString());
        if (!k)
            return inconnu(a["layer"].toString());
        id = js(k->id);
        n = k->nom;
    }
    const QString prop = js(a["property"]), ts = QString::number(t, 'g', 12);
    if (nom == "add_layer") {
        static const QHash<QString, QString> genres = {{"text", "texte"}, {"shape", "forme"}, {"solid", "couleur"}, {"null", "nul"}, {"camera", "camera"}};
        const QString g = genres.value(a["type"].toString());
        if (g.isEmpty())
            return Reponse::echec("Unknown type.");
        const QString nomCalque = a["name"].toString(a["text"].toString());
        QString code = QStringLiteral("var id = motion.nouveauCalque(%1, %2);\n").arg(js(g), js(nomCalque));
        const QList<QPair<const char *, const char *>> champs = {{"text", "texte"}, {"color", "couleur"}, {"in", "entree"}, {"out", "sortie"}};
        for (const auto &[en, fr] : champs)
            if (a.contains(QLatin1String(en)))
                code += QStringLiteral("motion.regler(id, '%1', %2);\n").arg(QLatin1String(fr), js(a[QLatin1String(en)]));
        if (a.contains("position"))
            code += QStringLiteral("motion.poser(id, 'position', %1);\n").arg(js(a["position"]));
        code += QStringLiteral("motion.choisir([id]); motion.ecrire('Layer id: ' + id);");
        return script(tr("ajouter « %1 »").arg(nomCalque.isEmpty() ? a["type"].toString() : nomCalque), code);
    }
    if (nom == "set_layer") {
        QString code;
        const QList<QPair<const char *, const char *>> champs = {{"name", "nom"}, {"text", "texte"}, {"color", "couleur"}, {"font", "police"},
                                                                 {"visible", "visible"}, {"in", "entree"}, {"out", "sortie"}};
        for (const auto &[en, fr] : champs)
            if (a.contains(QLatin1String(en)))
                code += QStringLiteral("motion.regler(%1, '%2', %3);\n").arg(id, QLatin1String(fr), js(a[QLatin1String(en)]));
        if (a.contains("parent")) {
            const QString pa = a["parent"].toString();
            const Calque *k = pa.isEmpty() ? nullptr : trouver(pa);
            if (!pa.isEmpty() && !k)
                return inconnu(pa);
            for (const Calque *x = k; x; x = trouver(x->parent)) // jamais son propre parent, même de loin
                if (js(x->id) == id)
                    return Reponse::echec("A layer cannot be its own parent.");
            code += QStringLiteral("motion.regler(%1, 'parent', %2);\n").arg(id, js(k ? k->id : QString()));
        }
        return script(tr("modifier « %1 »").arg(n), code);
    }
    if (nom == "set_property")
        return script(tr("régler « %1 »").arg(n), QStringLiteral("motion.poser(%1, %2, %3, %4);").arg(id, prop, js(a["value"]), ts));
    if (nom == "add_keyframe")
        return script(tr("image clé sur « %1 »").arg(n), QStringLiteral("motion.cle(%1, %2, %3, %4, %5);")
                                                             .arg(id, prop, ts, js(a["value"]), js(a["easing"].toString())));
    if (nom == "clear_keyframes")
        return script(tr("effacer les images clés de « %1 »").arg(n), QStringLiteral("motion.effacerCles(%1, %2);").arg(id, prop));
    if (nom == "add_effect")
        return script(tr("effet sur « %1 »").arg(n), QStringLiteral("motion.ecrire('Settings: effet' + motion.effet(%1, %2) + '/... (see read_layer)');")
                                                         .arg(id, js(a["effect"])));
    if (nom == "remove_effect")
        return script(tr("enlever un effet de « %1 »").arg(n), QStringLiteral("motion.supprimerEffet(%1, %2);").arg(id).arg(a["index"].toInt()));
    if (nom == "apply_preset")
        return script(tr("préréglage « %1 »").arg(a["preset"].toString()), QStringLiteral("const n = motion.prereglage(%1, %2, %3); if (n) motion.ecrire('Layer id: ' + n);")
                          .arg(js(a["preset"]), js(a["layers"].isArray() ? a["layers"] : QJsonValue(QJsonArray()))).arg(ts));
    if (nom == "apply_animation")
        return script(tr("animer « %1 »").arg(n), QStringLiteral("motion.animation(%1, %2, %3, %4);")
                                                      .arg(id, js(a["animation"])).arg(std::max(0.05, a["duration"].toDouble(1))).arg(ts));
    if (nom == "duplicate_layer")
        return script(tr("dupliquer « %1 »").arg(n), QStringLiteral("motion.ecrire('Layer id: ' + motion.dupliquer(%1));").arg(id));
    if (nom == "delete_layer")
        return script(tr("supprimer « %1 »").arg(n), QStringLiteral("motion.supprimer(%1);").arg(id));
    if (nom == "move_in_time")
        return script(tr("décaler « %1 »").arg(n), QStringLiteral("motion.decaler(%1, %2);").arg(id).arg(a["seconds"].toDouble(), 0, 'g', 12));
    if (nom == "order_layer") {
        d->modifier(tr("ordre de « %1 »").arg(n), [&](Projet &p) {
            Composition &x = *p.composition(p.active);
            for (int i = 0; i < x.calques.size(); ++i)
                if (js(x.calques[i].id) == id)
                    return x.calques.move(i, std::clamp<int>(a["index"].toInt(), 0, int(x.calques.size()) - 1));
        });
        return Reponse::ok("Done.");
    }
    return Reponse::echec("Unknown tool.");
}
