cmake_minimum_required(VERSION 3.21)
project(PixaneMotion VERSION 0.4.0 LANGUAGES CXX)

# Pixane Motion — animation et effets, logiciel de la Suite Pixane (Licence Pixane 1.3)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Outils de développement communs à la Suite (voir CLAUDE.md) : Qt 6 et bibliothèques vcpkg (FFmpeg LGPL)
set(PIXANE_DEV "D:/dev-pixane" CACHE PATH "Dossier des outils de développement")
set(PIXANE_QT "${PIXANE_DEV}/Qt/6.10.3/msvc2022_64")
set(PIXANE_VCPKG "${PIXANE_DEV}/deps/vcpkg_installed/x64-windows")
list(APPEND CMAKE_PREFIX_PATH "${PIXANE_QT}")

find_package(Qt6 REQUIRED COMPONENTS Widgets Svg Network Multimedia Qml CorePrivate)

set(PIXANE_COEUR
    src/projet.cpp src/projet.h
    src/agencement.cpp src/agencement.h
    src/integres.cpp src/integres.h
    src/effets.cpp src/effets.h
    src/effets_plus.cpp src/effets_plus.h
    src/prereglages.cpp src/prereglages.h
    src/rendu.cpp src/rendu.h
    src/exportation.cpp src/exportation.h src/calcul_images.h
    src/media.cpp src/media.h
    src/suivi.cpp src/suivi.h
    src/rythme.cpp src/rythme.h
    src/lottie.cpp src/lottie.h src/import_lottie.cpp src/import_lottie.h src/import_svg.cpp src/import_svg.h
    src/marionnette.cpp src/marionnette.h
    src/psd.cpp src/psd.h
    src/auto_anim.cpp src/auto_anim.h
    src/scripts.cpp src/scripts.h
    src/page_web.cpp src/page_web.h
    src/particules.cpp src/particules.h
    src/incrustation.cpp src/incrustation.h
    src/etalonnage.cpp src/etalonnage.h
    src/modeles.cpp src/modeles.h
    src/cles.cpp src/cles.h
    src/ligne_commande.cpp src/ligne_commande.h
    src/lumieres.cpp src/lumieres.h
    src/relief.cpp src/relief.h
    src/changements.cpp src/changements.h src/carte3d.cpp src/carte3d.h src/modele3d.cpp src/modele3d.h src/objets3d_texte.cpp
    src/nuage3d.cpp src/nuage3d.h
    src/scene3d.cpp src/scene3d.h
    src/environnement3d.cpp src/environnement3d.h src/ombres3d.cpp
    src/armature3d.cpp src/armature3d.h
    src/trace.cpp src/trace.h
    src/contours.cpp src/contours.h
    src/expressions.cpp src/expressions.h
    src/animations_pretes.cpp src/animations_pretes.h
    src/eclatement.cpp src/eclatement.h
    src/suivi_camera.cpp src/suivi_camera.h
    src/detourage_ia.cpp src/detourage_ia.h
    src/ofx_hote.cpp src/ofx_hote.h
    src/journal_bord.cpp src/journal_bord.h
)
find_library(PIXANE_ZLIB NAMES z zlib libz HINTS "${PIXANE_VCPKG}/lib" NO_DEFAULT_PATH REQUIRED)   # scènes .spz
if(MSVC)
    add_link_options(/STACK:8388608)     # un calque a beaucoup de réglages : la pile d'origine (1 Mo) est trop juste
endif()
add_library(pixane_motion_coeur STATIC ${PIXANE_COEUR})
target_include_directories(pixane_motion_coeur PUBLIC src "${PIXANE_VCPKG}/include" tiers/openfx)
target_link_libraries(pixane_motion_coeur PUBLIC Qt6::Widgets Qt6::Qml
    "${PIXANE_VCPKG}/lib/avformat.lib" "${PIXANE_VCPKG}/lib/avcodec.lib" "${PIXANE_VCPKG}/lib/avfilter.lib"
    "${PIXANE_VCPKG}/lib/avutil.lib" "${PIXANE_VCPKG}/lib/swscale.lib" "${PIXANE_VCPKG}/lib/swresample.lib" "${PIXANE_ZLIB}")

# programme d'exportation à part (file d'exportation)
add_executable(pixane_motion_export src/pixane_motion_export.cpp src/langue.cpp src/langue.h)
set_target_properties(pixane_motion_export PROPERTIES OUTPUT_NAME "pixane-motion-export")
target_link_libraries(pixane_motion_export PRIVATE pixane_motion_coeur Qt6::Gui)
target_compile_definitions(pixane_motion_export PRIVATE PIXANE_VERSION="${PROJECT_VERSION}")

# clé publique de la Suite (vérification des mises à jour), lue dans ressources/cle-publique-maj.pem
set(PIXANE_CLE_MAJ_FICHIER "${CMAKE_SOURCE_DIR}/ressources/cle-publique-maj.pem")
set(PIXANE_CLE_MAJ "")
if(EXISTS "${PIXANE_CLE_MAJ_FICHIER}")
    file(READ "${PIXANE_CLE_MAJ_FICHIER}" PIXANE_CLE_MAJ)
    string(REPLACE "\r" "" PIXANE_CLE_MAJ "${PIXANE_CLE_MAJ}")
    string(REPLACE "\n" "\\n" PIXANE_CLE_MAJ "${PIXANE_CLE_MAJ}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/ressources")
configure_file(src/cle_maj.h.in "${CMAKE_BINARY_DIR}/cle_maj.h" @ONLY)

add_executable(PixaneMotion WIN32
    src/aide.cpp src/aide.h
    src/dossiers.cpp src/dossiers.h
    src/dialogue_detourage.cpp src/dialogue_detourage.h
    src/moteur_ia.cpp src/moteur_ia.h
    src/modeles_ia.cpp src/modeles_ia.h
    src/dialogue_contours.cpp src/dialogue_contours.h
    src/polices_chaud.cpp src/polices_chaud.h src/installation_polices.cpp src/installation_polices.h
    src/preferences.cpp src/preferences.h
    src/signature_maj.cpp src/signature_maj.h
    src/main.cpp src/singe.h
    src/fenetre.cpp src/fenetre.h src/barre_options.cpp src/barre_options.h src/essai_options.cpp src/glisseur.h
    src/document.cpp src/document.h
    src/visionneuse.cpp src/visionneuse.h src/visionneuse_plume.cpp
    src/ligne_temps.cpp src/ligne_temps.h src/temps_affiche.cpp src/temps_affiche.h
    src/editeur_courbes.cpp src/editeur_courbes.h
    src/panneau_proprietes.cpp src/panneau_proprietes.h
    src/theme.cpp src/theme.h
    src/puissance.cpp src/puissance.h src/fenetres_travail.cpp src/fenetres_travail.h
    src/langue.cpp src/langue.h src/classeur_traduction.cpp src/classeur_traduction.h src/aidants.cpp src/aidants.h src/dialogue_traduire.cpp src/pages_options.cpp src/dialogue_traduire.h
    src/barre_perso.cpp src/barre_perso.h
    src/icones.cpp src/icones.h
    src/instance_unique.cpp src/instance_unique.h
    src/dialogue_export.cpp src/dialogue_export.h
    src/dialogue_suivi.cpp src/dialogue_suivi.h
    src/vue_schema.cpp src/vue_schema.h
    src/panneau_projet.cpp src/panneau_projet.h
    src/fenetre_placement.cpp src/fenetre_outils.cpp src/fenetre_3d.cpp src/visionneuse_3d.cpp src/essai_placement.cpp src/essai_galerie.cpp
    src/assistant.cpp src/assistant.h src/pilote_assistant.cpp src/pilote_assistant.h src/pastille_couleur.h
    src/file_export.cpp src/file_export.h
    src/lecture_son.cpp src/lecture_son.h
    src/journal_bord_qt.cpp src/journal_bord_qt.h
    src/rapport.cpp src/rapport.h
    src/avance_rendu.cpp src/avance_rendu.h
    src/apercu_pret.cpp src/apercu_pret.h
    src/carte_proprietes.cpp src/carte_proprietes.h
    src/galerie.cpp src/galerie.h
    src/occupation.cpp src/occupation.h src/carte_ia.h
    src/tutos_captures.cpp src/tutos_captures.h
    ressources/ressources.qrc
    ressources/pixane-motion.rc
)
set_target_properties(PixaneMotion PROPERTIES OUTPUT_NAME "Pixane Motion")
target_compile_definitions(PixaneMotion PRIVATE PIXANE_VERSION="${PROJECT_VERSION}" PIXANE_RACINE="${CMAKE_SOURCE_DIR}")
target_include_directories(PixaneMotion PRIVATE "${CMAKE_BINARY_DIR}")
target_link_libraries(PixaneMotion PRIVATE pixane_motion_coeur Qt6::Widgets Qt6::CorePrivate Qt6::Svg Qt6::Network Qt6::Multimedia dwmapi advapi32 bcrypt crypt32 pdh)
if(MSVC)
    add_compile_options(/utf-8)
    target_compile_options(PixaneMotion PRIVATE /utf-8 /W3)
    target_compile_options(pixane_motion_coeur PRIVATE /utf-8 /W3)
    target_compile_options(pixane_motion_export PRIVATE /utf-8)
    target_compile_definitions(pixane_motion_coeur PRIVATE _USE_MATH_DEFINES NOMINMAX)
    target_compile_definitions(PixaneMotion PRIVATE _USE_MATH_DEFINES NOMINMAX)
endif()

# DLL de FFmpeg (et de leurs bibliothèques) à côté du programme
file(GLOB PIXANE_DLL_FFMPEG "${PIXANE_VCPKG}/bin/*.dll")
add_custom_command(TARGET PixaneMotion POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PIXANE_DLL_FFMPEG} "$<TARGET_FILE_DIR:PixaneMotion>"
    VERBATIM)

# Qt à côté du programme (windeployqt)
add_custom_command(TARGET PixaneMotion POST_BUILD
    COMMAND "${PIXANE_QT}/bin/windeployqt.exe" --no-translations --no-compiler-runtime --no-opengl-sw
            "$<TARGET_FILE:PixaneMotion>" > NUL
    VERBATIM)

# textes fournis par Qt (boutons Annuler, Oui, Non, palette de couleurs, clic droit des champs…), dans toutes les langues
file(GLOB PIXANE_QM_QT "${PIXANE_QT}/translations/qtbase_*.qm")
add_custom_command(TARGET PixaneMotion POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:PixaneMotion>/translations"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PIXANE_QM_QT} "$<TARGET_FILE_DIR:PixaneMotion>/translations"
    VERBATIM)

# Relais du pilotage par un assistant IA (MCP par l'entrée / la sortie standard -> Pixane Motion sur 127.0.0.1)
add_executable(pixane_mcp src/pixane_mcp.cpp)
set_target_properties(pixane_mcp PROPERTIES OUTPUT_NAME "pixane-mcp")
target_compile_definitions(pixane_mcp PRIVATE NOMINMAX UNICODE _UNICODE)
if(MSVC)
    target_compile_options(pixane_mcp PRIVATE /utf-8 /W3)
endif()
target_link_libraries(pixane_mcp PRIVATE Qt6::Core Qt6::Network)
add_dependencies(PixaneMotion pixane_mcp)

# essais automatiques
add_executable(essai_prereglages tests/essai_prereglages.cpp)
target_link_libraries(essai_prereglages PRIVATE pixane_motion_coeur Qt6::Gui)
target_include_directories(essai_prereglages PRIVATE src)
if(MSVC)
    target_compile_options(essai_prereglages PRIVATE /utf-8)
    target_compile_definitions(essai_prereglages PRIVATE _USE_MATH_DEFINES NOMINMAX)
endif()
add_executable(essai_coeur tests/essai_coeur.cpp)
target_link_libraries(essai_coeur PRIVATE pixane_motion_coeur Qt6::Gui)
target_include_directories(essai_coeur PRIVATE src)
if(MSVC)
    target_compile_options(essai_coeur PRIVATE /utf-8)
    target_link_options(essai_coeur PRIVATE /STACK:16777216)   # main() très long : beaucoup de calques en même temps
endif()

# module OpenFX d'essai (pas livré) : build/ofx-essai/PixaneEssai.ofx.bundle/Contents/Win64/PixaneEssai.ofx
add_library(ofx_essai MODULE tests/ofx_essai.cpp)
target_include_directories(ofx_essai PRIVATE tiers/openfx)
set_target_properties(ofx_essai PROPERTIES OUTPUT_NAME PixaneEssai PREFIX "" SUFFIX ".ofx"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ofx-essai/PixaneEssai.ofx.bundle/Contents/Win64"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/ofx-essai/PixaneEssai.ofx.bundle/Contents/Win64")
if(MSVC)
    target_compile_options(ofx_essai PRIVATE /utf-8)
endif()
add_dependencies(essai_coeur ofx_essai)

add_executable(essai_export tests/essai_export.cpp)
target_link_libraries(essai_export PRIVATE pixane_motion_coeur Qt6::Gui)
if(MSVC)
    target_compile_options(essai_export PRIVATE /utf-8)
endif()
add_dependencies(PixaneMotion pixane_motion_export)

# vitesse de la 3D (build/essai_carte.exe)
add_executable(essai_carte tests/essai_carte.cpp)
target_link_libraries(essai_carte PRIVATE pixane_motion_coeur Qt6::Gui)
if(MSVC)
    target_compile_options(essai_carte PRIVATE /utf-8)
endif()

add_executable(essai_decodage tests/essai_decodage.cpp)
target_link_libraries(essai_decodage PRIVATE pixane_motion_coeur Qt6::Gui)
if(MSVC)
    target_compile_options(essai_decodage PRIVATE /utf-8)
endif()

# épreuves : six projets de démonstration refaits pour comparaison (build/fabrique_epreuves.exe)
add_executable(fabrique_epreuves tests/epreuves.cpp)
target_link_libraries(fabrique_epreuves PRIVATE pixane_motion_coeur Qt6::Gui)
if(MSVC)
    target_compile_options(fabrique_epreuves PRIVATE /utf-8)
endif()

# suivi de caméra 3D d'un projet, sans fenêtre (build/essai_camera.exe)
add_executable(essai_camera tests/essai_camera.cpp)
target_link_libraries(essai_camera PRIVATE pixane_motion_coeur Qt6::Gui)
if(MSVC)
    target_compile_options(essai_camera PRIVATE /utf-8)
endif()

# démonstrations des nouveautés du 10/12/2026 : relief, éclatement, suivi de caméra 3D (build/fabrique_demos.exe)
add_executable(fabrique_demos tests/demonstrations.cpp)
target_link_libraries(fabrique_demos PRIVATE pixane_motion_coeur Qt6::Gui)
if(MSVC)
    target_compile_options(fabrique_demos PRIVATE /utf-8)
endif()
