// Icônes des commandes des menus (barre d'outils personnalisable) : une par commande, d'après son identifiant
// (DialogueBarre::nommer). « =nom » renvoie à une autre icône. Grille 24 × 24, trait 1,8 ;
// stroke="A" / fill="A" = couleur d'accent, fill="C" = couleur du trait. Inclus par icones.cpp.
// Même principe et mêmes dessins pour les commandes communes que dans Pixane Video.

#define MARQUEUR R"(<path d="M6.5 3.5h11v10L12 19l-5.5-5.5z"/>)"
#define PUCE R"(<rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9.5 3v3M14.5 3v3M9.5 18v3M14.5 18v3M3 9.5h3M3 14.5h3M18 9.5h3M18 14.5h3"/>)"
#define DOC R"(<path d="M13 3.5H6.5A1.5 1.5 0 0 0 5 5v14a1.5 1.5 0 0 0 1.5 1.5h11A1.5 1.5 0 0 0 19 19V9.5z"/><path d="M13 3.5v6h6"/>)"
#define FLECHES_TOUR R"(<path d="M20 12a8 8 0 0 1-14 5.3M4 12a8 8 0 0 1 14-5.3"/><path stroke="A" d="M18 3v3.7h-3.7M6 21v-3.7h3.7"/>)"
#define TEXTE_DANS(t, taille) "<text x=\"12\" y=\"15.6\" font-family=\"Segoe UI, Arial\" font-weight=\"bold\" font-size=\"" taille "\" text-anchor=\"middle\" stroke=\"none\" fill=\"A\">" t "</text>"
#define T_ECRAN(x) R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/>)" x
#define DUREE(t) R"(<circle cx="12" cy="13" r="8"/><path d="M10 2.5h4M12 2.5V5"/><text x="12" y="15.6" font-family="Segoe UI, Arial" font-weight="bold" font-size="6.5" text-anchor="middle" stroke="none" fill="A">)" t "</text>"
#define AXES(c) R"(<path d="M3.5 3.5v17h17"/><path stroke="A" d=")" c R"("/>)"
#define POINT(x, y) "<circle stroke=\"none\" fill=\"A\" cx=\"" x "\" cy=\"" y "\" r=\"1.1\"/>"

const QHash<QString, QString> &commandes()
{
    static const QHash<QString, QString> d = {
        // Fichier
        {"Fichier/Nouveau projet", DOC R"(<path stroke="A" d="M12 12.5v5M9.5 15h5"/>)"},
        {"Fichier/Ouvrir…", "=ouvrir"},
        {"Fichier/Enregistrer", "=enregistrer"},
        {"Fichier/Enregistrer sous…", R"(<path d="M12.5 20.5h-7A1.5 1.5 0 0 1 4 19V5a1.5 1.5 0 0 1 1.5-1.5h10l4 4v4"/><path d="M7.5 3.5V8h6.5V3.5M7 20.5v-6h4"/><path stroke="A" d="M14 20.5l.6-2.6 4.6-4.6 2 2-4.6 4.6z"/>)"},
        {"Fichier/Importer…", "=importer"},
        {"Fichier/Exporter…", "=exporter"},
        {"Fichier/Exporter l'image affichée…", R"(<rect x="3.5" y="7.5" width="17" height="13" rx="1.5"/><path d="M3.5 18l4.5-4.5 3.5 3.5 2-2 3.5 3.5"/><path stroke="A" d="M12 11V2.5M9.5 5 12 2.5 14.5 5"/>)"},
        {"Fichier/Exporter en Lottie (sites, applications)…", R"(<path d="M8 4C6 4 5.5 5 5.5 7v2c0 1.5-1 3-2.5 3 1.5 0 2.5 1.5 2.5 3v2c0 2 .5 3 2.5 3M16 4c2 0 2.5 1 2.5 3v2c0 1.5 1 3 2.5 3-1.5 0-2.5 1.5-2.5 3v2c0 2-.5 3-2.5 3"/><path stroke="A" d="M10 9v6l5-3z"/>)"},
        {"Fichier/Exporter en page web interactive…", R"(<rect x="3" y="4" width="18" height="16" rx="1.5"/><path d="M3 8.5h18M6 6.3h.01M8.5 6.3h.01"/><path stroke="A" d="M11 11v7l2-2 1.5 3 1.5-.7-1.5-3h3z"/>)"},
        {"Fichier/Enregistrer comme modèle de titre pour Pixane Video…", R"(<rect x="3.5" y="4.5" width="17" height="15" rx="1.5"/><path d="M7.5 4.5v15M16.5 4.5v15"/><path stroke="A" d="M10 9h4M12 9v6"/>)"},
        {"Fichier/Importer un PSD en calques…", R"(<path d="M3 12l9 4.5 9-4.5M3 16.5 12 21l9-4.5"/><path stroke="A" d="M12 2.5v9M9 8.5l3 3 3-3"/>)"},
        {"Fichier/Quitter", R"(<path d="M13.5 4.5H6A1.5 1.5 0 0 0 4.5 6v12A1.5 1.5 0 0 0 6 19.5h7.5"/><path stroke="A" d="M10 12h10.5M17 8.5l3.5 3.5-3.5 3.5"/>)"},
        // Édition
        {"Édition/Annuler", "=annuler"},
        {"Édition/Rétablir", "=retablir"},
        {"Édition/Copier (images clés ou calques)", R"(<rect x="8.5" y="8.5" width="11.5" height="11.5" rx="1.5"/><path d="M15.5 8.5V5.5A1.5 1.5 0 0 0 14 4H5.5A1.5 1.5 0 0 0 4 5.5V14a1.5 1.5 0 0 0 1.5 1.5h3"/>)"},
        {"Édition/Coller (à la tête de lecture)", R"(<path d="M8.5 5h-2A1.5 1.5 0 0 0 5 6.5v13A1.5 1.5 0 0 0 6.5 21h11a1.5 1.5 0 0 0 1.5-1.5v-13A1.5 1.5 0 0 0 17.5 5h-2"/><rect x="8.5" y="3" width="7" height="4" rx="1"/><path stroke="A" d="M9 12h6M9 16h4"/>)"},
        {"Édition/Dupliquer", R"(<rect x="3.5" y="3.5" width="11" height="11" rx="1.5"/><rect stroke="A" x="9.5" y="9.5" width="11" height="11" rx="1.5"/><path stroke="A" d="M15 13v4M13 15h4"/>)"},
        {"Édition/Couper le calque ici", "=rasoir"},
        {"Édition/Supprimer", "=supprimer"},
        {"Édition/Préférences…", "=reglages"},
        // Composition
        {"Composition/Nouvelle composition…", R"(<rect x="3" y="5" width="13" height="14" rx="1.5"/><path d="M3 9h13M3 15h13"/><path stroke="A" d="M19.5 9v6M16.5 12h6"/>)"},
        {"Composition/Réglages de la composition…", T_ECRAN(R"(<path d="M7 9h10M7 15h10"/><path stroke="A" d="M10 7.5v3M14 13.5v3"/>)")},
        {"Composition/Précomposer les calques choisis", R"(<rect x="3" y="3" width="18" height="18" rx="2"/><rect stroke="A" x="7" y="7" width="10" height="10" rx="1.5"/><path d="M10 10.5h4M10 13.5h4"/>)"},
        {"Composition/Trouver le rythme de la musique (calque choisi)", R"(<path d="M3.5 3.5h6v6l-3 3-3-3zM14.5 3.5h6v6l-3 3-3-3z"/><path stroke="A" d="M10 21v-5.5l6-1.5v5.5"/><circle stroke="A" cx="8.5" cy="21" r="1.5"/><circle stroke="A" cx="14.5" cy="19.5" r="1.5"/>)"},
        {"Composition/Ajouter un marqueur de composition", MARQUEUR R"(<path stroke="A" d="M12 6.5v6M9 9.5h6"/>)"},
        {"Composition/Ajouter un marqueur sur le calque choisi", R"(<path d="M8 2.5h8v6.5l-4 4-4-4z"/><rect x="3" y="16" width="18" height="5" rx="1"/><path stroke="A" d="M12 4.5v3M10.5 6h3"/>)"},
        {"Composition/Marqueur précédent", R"(<path d="M12.5 4h8v7.5l-4 4-4-4z"/><path stroke="A" d="M10 12H3M5.5 9.5 3 12l2.5 2.5"/>)"},
        {"Composition/Marqueur suivant", R"(<path d="M3.5 4h8v7.5l-4 4-4-4z"/><path stroke="A" d="M14 12h7M18.5 9.5 21 12l-2.5 2.5"/>)"},
        {"Composition/Début de la zone de travail ici", R"(<path d="M3.5 20.5h17M12 12h8"/><path stroke="A" d="M9 4.5H6v12h3"/>)"},
        {"Composition/Fin de la zone de travail ici", R"(<path d="M3.5 20.5h17M4 12h8"/><path stroke="A" d="M15 4.5h3v12h-3"/>)"},
        {"Composition/Zone de travail : toute la composition", R"(<path d="M3.5 20.5h17M9 12h6"/><path stroke="A" d="M6.5 4.5h-3v12h3M17.5 4.5h3v12h-3"/>)"},
        {"Composition/Raccourcir la composition à la zone de travail", R"(<rect x="3" y="5" width="18" height="14" rx="1.5"/><path stroke="A" d="M9.5 8.5h-2v7h2M14.5 8.5h2v7h-2"/><path d="M3 12h2.5M18.5 12H21"/>)"},
        // Calque > Nouveau
        {"Calque/Nouveau/Texte", "=texte"},
        {"Calque/Nouveau/Forme", R"(<rect x="3" y="3" width="10" height="10" rx="1.5"/><circle stroke="A" cx="15" cy="15" r="5.5"/>)"},
        {"Calque/Nouveau/Couleur unie", R"(<rect x="4" y="4" width="16" height="16" rx="2"/><rect stroke="none" fill="A" x="7" y="7" width="10" height="10" rx="1"/>)"},
        {"Calque/Nouveau/Objet nul (pour guider d'autres calques)", R"(<rect x="5" y="5" width="14" height="14" rx="1.5" stroke-dasharray="2.5 2.5"/><path stroke="A" d="M12 8v8M8 12h8"/>)"},
        {"Calque/Nouveau/Calque d'effets (agit sur tout ce qui est dessous)", R"(<path d="M3 12l9 4.5 9-4.5M3 16.5 12 21l9-4.5"/><path stroke="A" d="M12 2.5l1.3 3 3 1.3-3 1.3-1.3 3-1.3-3-3-1.3 3-1.3z"/>)"},
        {"Calque/Nouveau/Caméra (pour les calques 3D)", R"(<rect x="2.5" y="7" width="13" height="10" rx="1.5"/><path stroke="A" d="M15.5 10.5l6-3v9l-6-3"/>)"},
        {"Calque/Nouveau/Lumière (éclaire les calques 3D, ombres)", R"(<path d="M9 18h6M10 21h4"/><path stroke="A" d="M12 3a6 6 0 0 0-3.5 10.9c.6.5 1 1.2 1 2V16h5v-.1c0-.8.4-1.5 1-2A6 6 0 0 0 12 3z"/>)"},
        {"Calque/Nouveau/Dessin (image par image)", R"(<rect x="3" y="3" width="13" height="13" rx="1.5"/><path stroke="A" d="M10 21l.8-3.3 7.5-7.5 2.5 2.5-7.5 7.5z"/>)"},
        {"Calque/Nouveau/Graphique à barres (données CSV)…", R"(<path d="M3.5 20.5h17"/><rect x="5" y="12" width="3" height="8.5" rx=".5"/><rect stroke="A" x="10.5" y="6" width="3" height="14.5" rx=".5"/><rect x="16" y="9" width="3" height="11.5" rx=".5"/>)"},
        // modèles
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Bandeau : barre qui glisse (nom, fonction)", T_ECRAN(R"(<rect stroke="A" x="6" y="13" width="9" height="3.5" rx=".8"/><path d="M17 14.75h2"/>)")},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Bandeau : ligne qui se dessine (nom, fonction)", T_ECRAN(R"(<path d="M6.5 13h7"/><path stroke="A" d="M6.5 16h10"/>)")},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Titre centré (titre, sous-titre)", T_ECRAN(R"(<path stroke="A" d="M7 10.5h10"/><path d="M9 14h6"/>)")},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Titre de chapitre (numéro, titre)", T_ECRAN(R"(<path stroke="A" d="M7 8.5l1.5-1v8"/><path d="M11.5 10h6M11.5 13.5h4"/>)")},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Logo : apparition avec éclat", R"(<circle stroke="A" cx="12" cy="12" r="4"/><path d="M12 2.5v3M12 18.5v3M2.5 12h3M18.5 12h3M5.3 5.3l2.1 2.1M16.6 16.6l2.1 2.1M5.3 18.7l2.1-2.1M16.6 7.4l2.1-2.1"/>)"},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Transition : volets de couleur", T_ECRAN(R"(<rect stroke="none" fill="A" x="7" y="4.5" width="3" height="15"/><rect stroke="none" fill="A" x="13" y="4.5" width="3" height="15" opacity=".55"/>)")},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Transition : cercle qui s'ouvre", T_ECRAN(R"(<circle stroke="A" cx="12" cy="12" r="3.5"/><path d="M7 7l1.5 1.5M17 7l-1.5 1.5M7 17l1.5-1.5M17 17l-1.5-1.5"/>)")},
        {"Calque/Nouveau/Modèle (bandeau, titre, logo, transition)/Bouton « S'abonner » (réseaux sociaux)", R"(<rect stroke="A" x="2.5" y="7" width="19" height="10" rx="5"/><path d="M9.5 14.5h5M10.5 14.5v-3a1.5 1.5 0 0 1 3 0v3M12 16v.01"/>)"},
        // particules
        {"Calque/Nouveau/Particules/Particules (réglage libre)", R"(<circle cx="6" cy="6" r="1"/><circle cx="18" cy="5" r="1"/><circle cx="5" cy="15" r="1"/><circle cx="19" cy="14" r="1"/><circle cx="9" cy="19.5" r="1"/><circle cx="16" cy="19.5" r="1"/><path stroke="A" d="M12 8.5l1.2 2.6 2.6 1.2-2.6 1.2-1.2 2.6-1.2-2.6-2.6-1.2 2.6-1.2z"/>)"},
        {"Calque/Nouveau/Particules/Feu", R"(<path d="M12 21a6 6 0 0 0 6-6c0-4-3-6-4-10-1 2.5-2 3.5-3.5 4.5C9.5 8 9.5 6.5 10 5c-2.5 2-4 6-4 10a6 6 0 0 0 6 6z"/><path stroke="A" d="M12 21a2.5 2.5 0 0 0 2.5-2.5c0-2-2.5-3.5-2.5-5-.8 1.5-2.5 3-2.5 5A2.5 2.5 0 0 0 12 21z"/>)"},
        {"Calque/Nouveau/Particules/Fumée", R"(<path d="M7 21c-2-2 2-4 0-6s2-4 0-6"/><path stroke="A" d="M12 21c-2-2 2-4 0-6s2-4 0-6 2-4 0-6"/><path d="M17 21c-2-2 2-4 0-6s2-4 0-6"/>)"},
        {"Calque/Nouveau/Particules/Étincelles", R"(<path stroke="A" d="M9 4l1.3 3.2 3.2 1.3-3.2 1.3L9 13l-1.3-3.2-3.2-1.3 3.2-1.3z"/><path d="M17 12l.9 2.1 2.1.9-2.1.9L17 18l-.9-2.1-2.1-.9 2.1-.9zM6 17.5v3M4.5 19h3"/>)"},
        {"Calque/Nouveau/Particules/Explosion", R"(<path stroke="A" d="M12 3l1.8 4.6 4.4-2.2-1.6 4.7 4.9 1.1-4.5 2.2 2.6 4.3-4.8-1.3-.8 5-2-4.6-3.4 3.6.4-5-4.9-.3 4-3-3.2-3.8 4.9.8z"/>)"},
        {"Calque/Nouveau/Particules/Neige", R"(<path d="M12 3v18M4.2 7.5l15.6 9M4.2 16.5l15.6-9"/><path stroke="A" d="M10 4.5 12 6l2-1.5M10 19.5 12 18l2 1.5"/>)"},
        {"Calque/Nouveau/Particules/Pluie", R"(<path d="M7 14a4 4 0 0 1 .5-8 5 5 0 0 1 9.5 1.5A3.3 3.3 0 0 1 17 14z"/><path stroke="A" d="M8 17l-1 3M12 17l-1 3M16 17l-1 3"/>)"},
        {"Calque/Nouveau/Particules/Poussière magique", R"(<path d="M4 20 15 9"/><path stroke="A" d="M17 3l.8 2 2 .8-2 .8-.8 2-.8-2-2-.8 2-.8z"/>)" POINT("20", "11") POINT("12", "4") POINT("20.5", "15.5")},
        {"Calque/Nouveau/Particules/Confettis", R"(<path d="M5 5l2 1M16 5l2-1M6 12l-2 1M9 17l-1 2M19 19l1-2"/><path stroke="A" d="M10.5 3.5l-1 2M19 10l1 2M12.5 10l1.5 1M15 16l2 1"/>)"},
        {"Calque/Nouveau/Particules/Désintégration (le calque part en poussière)", R"(<rect x="3" y="6" width="7" height="12" rx="1"/>)" POINT("13", "8") POINT("14", "12.5") POINT("13", "16.5") POINT("17", "10") POINT("17.5", "15") POINT("20.5", "7.5") POINT("21", "13")},
        // Animation
        {"Animation/Image clé ici (propriétés animées du calque)", "=cle"},
        {"Animation/Détourer un élément de la vidéo (IA)…", R"(<circle cx="12" cy="8.5" r="3.5"/><path d="M5.5 20.5a6.5 6.5 0 0 1 13 0"/><rect stroke="A" x="2.5" y="2.5" width="19" height="19" rx="2" stroke-dasharray="2.5 2.5"/>)"},
        {"Animation/Enlever un élément de la vidéo (IA)…", R"(<path d="M9.5 3.5 16 7v7l-6.5 3.5L3 14V7z"/><path d="M3 7l6.5 3.5L16 7M9.5 10.5v7"/><path stroke="A" d="M15.5 15.5l5 5M20.5 15.5l-5 5"/>)"},
        {"Animation/Suivre un mouvement de la vidéo…", R"(<circle cx="12" cy="12" r="6"/><path d="M12 2.5v4M12 17.5v4M2.5 12h4M17.5 12h4"/><circle stroke="A" cx="12" cy="12" r="1.5"/>)"},
        {"Animation/Suivre la caméra 3D de la vidéo…", R"(<path d="M12 12V3.5M12 12l7.5 4.5M12 12l-7.5 4.5"/><path stroke="A" d="M10 5.5l2-2 2 2M17 18.2l2.5-1.7-.6-2.8M5.1 13.7l-.6 2.8 2.5 1.7"/>)"},
        {"Animation/Caler les images clés choisies sur les temps de la musique", R"(<path stroke="A" d="M7 3.5l3.5 3.5L7 10.5 3.5 7z"/><path d="M13 20v-9l7-2v9"/><circle cx="11" cy="20" r="2"/><circle cx="18" cy="18" r="2"/>)"},
        {"Animation/Animer automatiquement (affiche, PSD)", R"(<rect x="3" y="3" width="11" height="14" rx="1.5"/><path stroke="A" d="M13 21l7-7M19 8l.6 1.4 1.4.6-1.4.6-.6 1.4-.6-1.4-1.4-.6 1.4-.6z"/>)"},
        {"Animation/Image clé précédente", "=cle_prec"},
        {"Animation/Image clé suivante", "=cle_suiv"},
        {"Animation/Inverser le temps des images clés choisies", R"(<path d="M3 8h14M14 5l3 3-3 3"/><path stroke="A" d="M21 16H7M10 13l-3 3 3 3"/>)"},
        {"Animation/Répartir régulièrement les images clés choisies", R"(<path stroke="A" d="M5 8l3 3-3 3-3-3zM12 8l3 3-3 3-3-3zM19 8l3 3-3 3-3-3z"/><path d="M5 19h14M5 17.5v3M12 17.5v3M19 17.5v3"/>)"},
        {"Animation/Étirer ou resserrer les images clés choisies…", R"(<path stroke="A" d="M8 6l3 3-3 3-3-3zM16 6l3 3-3 3-3-3z"/><path d="M3 18h18M3 18l2-1.8M3 18l2 1.8M21 18l-2-1.8M21 18l-2 1.8"/>)"},
        {"Animation/Plume : tracés libres et masques", R"(<path d="M12 21v-3.5M8 17.5h8l2-7-6-7.5-6 7.5z"/><path stroke="A" d="M12 3v6.5"/><circle stroke="A" cx="12" cy="11" r="1.5"/>)"},
        {"Animation/Marionnette : planter et tirer des épingles", R"(<circle cx="12" cy="5" r="2"/><path d="M12 7v7M12 14l-3 6M12 14l3 6M6 10l6-1 6 1"/>)" POINT("6", "10") POINT("18", "10") POINT("9", "20") POINT("15", "20")},
        {"Animation/Enregistrer un mouvement à la souris (position)", R"(<path d="M3 19c3-1 4-6 8-7" stroke-dasharray="2 2.5"/><path stroke="A" d="M12 8v10l3-3 2 4 2-1-2-4h4z"/>)"},
        {"Animation/Lisser les images clés choisies", R"(<path d="M3 16l3-7 3 7 3-7"/><path stroke="A" d="M12 12.5c1.5-4 3-4 4.5 0s3 4 4.5 0"/>)"},
        {"Animation/Vitesse des images clés choisies/Linéaire", AXES("M6 18 19 5")},
        {"Animation/Vitesse des images clés choisies/Douce (entrée et sortie)", AXES("M6 18c7 0 6-13 13-13")},
        {"Animation/Vitesse des images clés choisies/Démarrage doux", AXES("M6 18c8 0 11-6 13-13")},
        {"Animation/Vitesse des images clés choisies/Arrivée douce", AXES("M6 18C8 11 11 5 19 5")},
        {"Animation/Vitesse des images clés choisies/Rebond", AXES("M6 18c3-13 6-13 8-13 1 4 2 4 2.5 0 .8 2 1.5 2 2.5 0")},
        {"Animation/Vitesse des images clés choisies/Élastique", AXES("M6 18c3 0 4-15 7-15s2 6 3.5 3 1.5-2 2.5-1")},
        {"Animation/Vitesse des images clés choisies/Maintien (saut)", AXES("M6 18h7V5h6")},
        // animations prêtes à l'emploi
        {"Animation/Animations prêtes à l'emploi/Apparaître en fondu", R"(<rect x="3" y="7" width="10" height="10" rx="1.5" stroke-dasharray="1.5 2.5"/><rect stroke="A" x="11" y="7" width="10" height="10" rx="1.5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Disparaître en fondu", R"(<rect stroke="A" x="3" y="7" width="10" height="10" rx="1.5"/><rect x="11" y="7" width="10" height="10" rx="1.5" stroke-dasharray="1.5 2.5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser depuis la gauche", R"(<rect stroke="A" x="12" y="7" width="9" height="10" rx="1.5"/><path d="M3 9h6M5 12h5M3 15h6"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser depuis la droite", R"(<rect stroke="A" x="3" y="7" width="9" height="10" rx="1.5"/><path d="M21 9h-6M19 12h-5M21 15h-6"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser depuis le haut", R"(<rect stroke="A" x="7" y="12" width="10" height="9" rx="1.5"/><path d="M9 3v6M12 5v5M15 3v6"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser depuis le bas", R"(<rect stroke="A" x="7" y="3" width="10" height="9" rx="1.5"/><path d="M9 21v-6M12 19v-5M15 21v-6"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser vers la gauche", R"(<rect x="12" y="7" width="9" height="10" rx="1.5"/><path stroke="A" d="M10 12H3M5.5 9.5 3 12l2.5 2.5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser vers la droite", R"(<rect x="3" y="7" width="9" height="10" rx="1.5"/><path stroke="A" d="M14 12h7M18.5 9.5 21 12l-2.5 2.5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser vers le haut", R"(<rect x="7" y="12" width="10" height="9" rx="1.5"/><path stroke="A" d="M12 10V3M9.5 5.5 12 3l2.5 2.5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Glisser vers le bas", R"(<rect x="7" y="3" width="10" height="9" rx="1.5"/><path stroke="A" d="M12 14v7M9.5 18.5 12 21l2.5-2.5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Grandir", R"(<rect x="9" y="9" width="6" height="6" rx="1"/><rect stroke="A" x="3.5" y="3.5" width="17" height="17" rx="2"/><path d="M5.5 5.5 8 8M18.5 5.5 16 8M5.5 18.5 8 16M18.5 18.5 16 16"/>)"},
        {"Animation/Animations prêtes à l'emploi/Rétrécir", R"(<rect stroke="A" x="9" y="9" width="6" height="6" rx="1"/><rect x="3.5" y="3.5" width="17" height="17" rx="2" stroke-dasharray="2 2.5"/><path d="M6 6l2 2M18 6l-2 2M6 18l2-2M18 18l-2-2"/>)"},
        {"Animation/Animations prêtes à l'emploi/Surgir avec un rebond", R"(<rect stroke="A" x="8" y="3.5" width="8" height="8" rx="1.5"/><path d="M4 20.5h16M6 17.5c1.5-3 3-3 4 0s2.5 3 4 0 2.5-3 4 0"/>)"},
        {"Animation/Animations prêtes à l'emploi/Arriver en tournant", R"~(<rect stroke="A" x="8.5" y="8.5" width="7" height="7" rx="1" transform="rotate(20 12 12)"/><path d="M4 12a8 8 0 0 1 14-5.3M18 3v3.7h-3.7"/>)~"},
        {"Animation/Animations prêtes à l'emploi/Tomber d'en haut et rebondir", R"(<path d="M12 2.5v7M9.5 7 12 9.5 14.5 7M4 21h16"/><rect stroke="A" x="8" y="12" width="8" height="6" rx="1"/>)"},
        {"Animation/Animations prêtes à l'emploi/Arriver de loin (dézoom)", R"(<rect stroke="A" x="7" y="7" width="10" height="10" rx="1.5"/><path d="M3 3l3 3M21 3l-3 3M3 21l3-3M21 21l-3-3M6 6H4M6 6V4M18 6h2M18 6V4M6 18H4M6 18v2M18 18h2M18 18v2"/>)"},
        {"Animation/Animations prêtes à l'emploi/Foncer vers l'écran (zoom)", R"(<rect stroke="A" x="9" y="9" width="6" height="6" rx="1"/><path d="M8 8 3.5 3.5M16 8l4.5-4.5M8 16l-4.5 4.5M16 16l4.5 4.5M3.5 3.5H6M3.5 3.5V6M20.5 3.5H18M20.5 3.5V6M3.5 20.5H6M3.5 20.5V18M20.5 20.5H18M20.5 20.5V18"/>)"},
        {"Animation/Animations prêtes à l'emploi/Partir avec un élan", R"(<rect x="3" y="12" width="7" height="7" rx="1"/><path stroke="A" d="M8 10c3-5 8-6 12-5M17 3l3 2-2 3"/>)"},
        {"Animation/Animations prêtes à l'emploi/Partir en tournant", R"~(<rect x="3.5" y="11" width="7" height="7" rx="1" transform="rotate(-15 7 14.5)"/><path stroke="A" d="M13 18a7 7 0 0 0 6-10M21.5 10.5 19 8l-2.5 2"/>)~"},
        {"Animation/Animations prêtes à l'emploi/Tomber", R"(<rect x="7" y="3" width="10" height="6" rx="1" stroke-dasharray="2 2"/><path stroke="A" d="M12 11v9M9 17l3 3 3-3"/>)"},
        {"Animation/Animations prêtes à l'emploi/Pulsation", R"(<path stroke="A" d="M2.5 12h4l2-5 3 10 2.5-7 1.5 2h6"/>)"},
        {"Animation/Animations prêtes à l'emploi/Secouer", R"(<rect stroke="A" x="8" y="6" width="8" height="12" rx="1.5"/><path d="M4.5 8 3 10l1.5 2L3 14l1.5 2M19.5 8l1.5 2-1.5 2 1.5 2-1.5 2"/>)"},
        {"Animation/Animations prêtes à l'emploi/Sauter", R"(<rect stroke="A" x="9" y="3.5" width="6" height="6" rx="1"/><path d="M4 20.5h16M6 18c2-6 10-6 12 0"/>)"},
        {"Animation/Animations prêtes à l'emploi/Balancer", R"(<path d="M12 3v9"/><rect stroke="A" x="8.5" y="12" width="7" height="7" rx="1"/><path d="M5 10a8 8 0 0 0 0 7M19 10a8 8 0 0 1 0 7"/>)"},
        {"Animation/Animations prêtes à l'emploi/Clignoter", R"(<rect stroke="A" x="8" y="8" width="8" height="8" rx="1.5"/><path d="M12 2.5V5M12 19v2.5M2.5 12H5M19 12h2.5M5 5l1.8 1.8M17.2 17.2 19 19M5 19l1.8-1.8M17.2 6.8 19 5"/>)"},
        {"Animation/Animations prêtes à l'emploi/Durée/0,3 s", DUREE("0,3")},
        {"Animation/Animations prêtes à l'emploi/Durée/0,6 s", DUREE("0,6")},
        {"Animation/Animations prêtes à l'emploi/Durée/1 s", DUREE("1")},
        {"Animation/Animations prêtes à l'emploi/Durée/1,5 s", DUREE("1,5")},
        {"Animation/Animations prêtes à l'emploi/Durée/2 s", DUREE("2")},
        {"Animation/Animations prêtes à l'emploi/Durée/3 s", DUREE("3")},
        // Affichage
        {"Affichage/Panneaux/PROJET", R"(<rect x="3" y="4" width="18" height="16" rx="1.5"/><path d="M9 4v16"/><path stroke="A" d="M5.5 8h1M5.5 11h1M5.5 14h1"/>)"},
        {"Affichage/Panneaux/PROPRIÉTÉS", R"(<rect x="3" y="4" width="18" height="16" rx="1.5"/><path d="M15 4v16"/><path stroke="A" d="M17 8h2M17 11h2M17 14h2"/>)"},
        {"Affichage/Panneaux/COURBES", R"(<rect x="3" y="4" width="18" height="16" rx="1.5"/><path stroke="A" d="M6 17c5 0 6-10 12-10"/>)"},
        {"Affichage/Panneaux/LIGNE DE TEMPS", "=ligne_temps"},
        {"Affichage/Panneaux/FILE D'EXPORTATION", R"(<path d="M3.5 6.5h10M3.5 12h10M3.5 17.5h7"/><path stroke="A" d="M18 20V10M15 13l3-3 3 3"/>)"},
        {"Affichage/Personnaliser la barre d'outils…", R"(<rect x="3" y="4" width="18" height="6" rx="1.5"/><path d="M6.5 7h.01M10 7h.01M13.5 7h.01"/><path stroke="A" d="M8 20.5l.8-3.3 7-7 2.5 2.5-7 7z"/>)"},
        {"Affichage/Feuille d'exposition : seulement les propriétés animées", R"(<path d="M10 6.5h10M10 12h10M10 17.5h10"/><path stroke="A" d="M5 4.5l2 2-2 2-2-2zM5 10l2 2-2 2-2-2z"/><path d="M4 17.5h2"/>)"},
        {"Affichage/Zoom avant", "=zoom_plus"},
        {"Affichage/Zoom arrière", "=zoom_moins"},
        {"Affichage/Toute la composition", "=ajuster"},
        {"Affichage/Taille réelle (100 %)", R"(<rect x="2.5" y="5" width="19" height="14" rx="2"/>)" TEXTE_DANS("1:1", "8.5")},
        {"Affichage/Afficher l'occupation du PC", R"(<path d="M4 17.5a8.5 8.5 0 1 1 16 0"/><path d="M6.5 13h.01M8.5 9.5h.01M12 8h.01M17.5 13h.01"/><path stroke="A" d="M12 16l4-5.5"/>)"},
        {"Affichage/Décoder les vidéos par la carte graphique", PUCE R"(<path stroke="A" d="M10.5 9.5v5l4-2.5z"/>)"},
        {"Affichage/Schéma des liens (parents, caches, compositions)", R"(<rect x="3" y="3" width="7" height="5" rx="1"/><rect x="14" y="9.5" width="7" height="5" rx="1"/><rect x="3" y="16" width="7" height="5" rx="1"/><path stroke="A" d="M10 5.5h2v13h-2M12 12h2"/>)"},
        {"Affichage/Ligne de temps : tout voir", R"(<path d="M3.5 7h17M3.5 17h17"/><rect stroke="A" x="6" y="9.5" width="12" height="5" rx="1"/><path d="M3 12h1.5M19.5 12H21"/>)"},
        {"Affichage/Thème/Comme Windows", R"(<circle cx="12" cy="12" r="8"/><path stroke="none" fill="A" d="M12 4a8 8 0 0 1 0 16z"/>)"},
        {"Affichage/Thème/Clair", "=soleil"},
        {"Affichage/Thème/Sombre", "=lune"},
        {"Affichage/Langue/Comme Windows", R"(<circle cx="12" cy="12" r="8.5"/><path d="M3.5 12h17M12 3.5c-2.5 2.5-3.5 5.5-3.5 8.5s1 6 3.5 8.5c2.5-2.5 3.5-5.5 3.5-8.5s-1-6-3.5-8.5"/>)"},
        {"Affichage/Langue/Français", R"(<rect x="2.5" y="5" width="19" height="14" rx="2"/>)" TEXTE_DANS("FR", "8.5")},
        {"Affichage/Langue/English", R"(<rect x="2.5" y="5" width="19" height="14" rx="2"/>)" TEXTE_DANS("EN", "8.5")},
        // Aide
        {"Aide/Guide de Pixane Motion", R"(<path d="M4 5.5A1.5 1.5 0 0 1 5.5 4H11v16H5.5A1.5 1.5 0 0 1 4 18.5zM13 4h5.5A1.5 1.5 0 0 1 20 5.5v13a1.5 1.5 0 0 1-1.5 1.5H13z"/><path stroke="A" d="M15.5 8.5h2M15.5 12h2"/>)"},
        {"Aide/Raccourcis", R"(<rect x="2.5" y="6" width="19" height="12" rx="1.5"/><path d="M6 9.5h.01M9.5 9.5h.01M13 9.5h.01M16.5 9.5h.01M6 13h.01M18 13h.01"/><path stroke="A" d="M8.5 14.5h7"/>)"},
        {"Aide/Modules OpenFX…", R"(<path d="M4 8h4a2 2 0 1 1 4 0h4v4a2 2 0 1 1 0 4v4H4v-4.5a2 2 0 1 0 0-3z"/><path stroke="A" d="M18.5 3.5v4M16.5 5.5h4"/>)"},
        {"Aide/Rechercher une mise à jour…", FLECHES_TOUR},
        {"Aide/Vérifier les mises à jour au démarrage", FLECHES_TOUR R"(<path d="M9 12l2 2 4-4"/>)"},
        {"Aide/Journal de fonctionnement…", DOC R"(<path stroke="A" d="M8.5 13h7M8.5 16.5h7"/>)"},
        {"Aide/Préparer un rapport pour l'auteur…", DOC R"(<path stroke="A" d="M8.5 13h7M8.5 16.5h4.5"/>)"},
        {"Aide/Ouvrir le dossier des journaux", R"(<path d="M3.5 18.5V6a1.5 1.5 0 0 1 1.5-1.5h4l2 2.5h8A1.5 1.5 0 0 1 20.5 8.5v10A1.5 1.5 0 0 1 19 20H5a1.5 1.5 0 0 1-1.5-1.5z"/><path stroke="A" d="M8 12h8M8 15.5h5"/>)"},
        {"Aide/À propos de Pixane Motion", "=info"},
    };
    return d;
}

#undef MARQUEUR
#undef PUCE
#undef DOC
#undef FLECHES_TOUR
#undef TEXTE_DANS
#undef T_ECRAN
#undef DUREE
#undef AXES
#undef POINT
