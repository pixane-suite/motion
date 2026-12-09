#include "page_web.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <cmath>

namespace motion {

namespace {
// avis de licence du lecteur, recopié dans chaque page (licence MIT)
const QString LICENCE = QStringLiteral(
    "lottie-web 5.12.2 - https://github.com/airbnb/lottie-web\n"
    "The MIT License (MIT) - Copyright (c) 2015 Bodymovin\n"
    "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated "
    "documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation "
    "the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to "
    "permit persons to whom the Software is furnished to do so, subject to the following conditions:\n"
    "The above copyright notice and this permission notice shall be included in all copies or substantial portions of "
    "the Software.\n"
    "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED "
    "TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE "
    "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF "
    "CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER "
    "DEALINGS IN THE SOFTWARE.");

QString html(QString s)
{
    return s.replace('&', QLatin1String("&amp;")).replace('<', QLatin1String("&lt;")).replace('>', QLatin1String("&gt;"))
        .replace('"', QLatin1String("&quot;"));
}
// texte placé dans un <script> : « </ » ne doit pas fermer la balise
QString dansScript(QString s)
{
    return s.replace(QLatin1String("</"), QLatin1String("<\\/"));
}
} // namespace

QString pageInteractive(const QJsonObject &lottie, const ReglagePage &r, const QString &lecteurJs)
{
    const double fr = lottie["fr"].toDouble(30), ip = lottie["ip"].toDouble(0), op = lottie["op"].toDouble(1);
    const int w = lottie["w"].toInt(1920), h = lottie["h"].toInt(1080);
    static const char *modes[] = {"chargement", "visible", "survol", "clic", "defilement", "souris"};
    QJsonArray etapes;
    QVector<double> e = r.etapes;
    std::sort(e.begin(), e.end());
    for (double t : e) {
        const double f = std::round(t * fr);
        if (f > ip && f < op - 1)
            etapes.append(f);
    }
    const QJsonObject reglage{{"mode", modes[int(r.declencheur)]}, {"boucle", r.boucle}, {"uneFois", r.uneFois},
                              {"etapes", etapes}, {"debut", ip}, {"fin", op - 1}};
    const QString titre = html(r.titre.isEmpty() ? lottie["nm"].toString() : r.titre);
    const bool bouton = r.declencheur == Declencheur::Clic;

    QString p;
    p += QStringLiteral("<!DOCTYPE html>\n<html>\n<head>\n<meta charset=\"utf-8\">\n"
                        "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<title>%1</title>\n")
             .arg(titre);
    p += QStringLiteral(
             "<style>\n"
             "  .pixane-anim { width: 100%; max-width: %1px; aspect-ratio: %1 / %2; margin: 0 auto; }\n"
             "  .pixane-anim[role=button] { cursor: pointer; }\n"
             "  .pixane-anim:focus-visible { outline: 3px solid #4F7CFF; outline-offset: 4px; }\n"
             "</style>\n</head>\n<body>\n")
             .arg(w).arg(h);
    if (r.declencheur == Declencheur::Defilement)   // de la place pour défiler (à enlever en l'intégrant à un site)
        p += QStringLiteral("<div style=\"height: 60vh\"></div>\n");
    p += QStringLiteral("<div class=\"pixane-anim\" id=\"pixane-anim\" %1aria-label=\"%2\"></div>\n")
             .arg(bouton ? QStringLiteral("role=\"button\" tabindex=\"0\" ") : QStringLiteral("role=\"img\" "), titre);
    if (r.declencheur == Declencheur::Defilement)
        p += QStringLiteral("<div style=\"height: 100vh\"></div>\n");
    p += QStringLiteral("<script>\n/* ") + LICENCE + QStringLiteral(" */\n") + dansScript(lecteurJs) + QStringLiteral("\n</script>\n");
    p += QStringLiteral("<script>\nvar PIXANE_ANIMATION = ") +
         dansScript(QString::fromUtf8(QJsonDocument(lottie).toJson(QJsonDocument::Compact))) + QStringLiteral(";\n");
    p += QStringLiteral("var PIXANE_REGLAGE = ") + QString::fromUtf8(QJsonDocument(reglage).toJson(QJsonDocument::Compact)) +
         QStringLiteral(";\n");
    // le lecteur : une seule fonction, sans rien d'autre à charger
    p += QStringLiteral(R"JS((function () {
  var R = PIXANE_REGLAGE, el = document.getElementById("pixane-anim");
  var calme = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
  var a = lottie.loadAnimation({ container: el, renderer: "svg", loop: false, autoplay: false,
                                animationData: PIXANE_ANIMATION, rendererSettings: { preserveAspectRatio: "xMidYMid meet" } });
  window.pixaneAnimation = a;
  var nb = R.fin - R.debut;
  // f compté depuis le début de l'animation (la plage entière est remise après un morceau joué)
  function aller(f) { a.resetSegments(true); a.goToAndStop(Math.max(0, Math.min(nb, f)), true); }
  function jouer() {
    if (calme) { aller(nb); return; }            // mouvements réduits demandés : l'image finale, sans animation
    a.resetSegments(true); a.loop = R.boucle; a.setDirection(1); a.goToAndPlay(0, true);
  }
  a.addEventListener("DOMLoaded", function () {
    aller(0);
    if (R.mode === "chargement") jouer();
    else if (R.mode === "visible") {
      var vu = false;
      new IntersectionObserver(function (es) {
        es.forEach(function (e) {
          if (e.isIntersecting && !(R.uneFois && vu)) { vu = true; jouer(); }
          else if (!e.isIntersecting && !R.uneFois) { a.stop(); aller(0); }
        });
      }, { threshold: 0.5 }).observe(el);
    } else if (R.mode === "survol") {
      el.addEventListener("mouseenter", function () { if (calme) return aller(nb); a.setDirection(1); a.play(); });
      el.addEventListener("mouseleave", function () { if (calme) return aller(0); a.setDirection(-1); a.play(); });
    } else if (R.mode === "clic") {
      var arrets = [R.debut].concat(R.etapes).concat([R.fin]);   // images de l'animation
      var ici = 0, avant = true;
      function suivant() {
        if (R.etapes.length === 0) {               // aller-retour
          if (calme) { avant = !avant; return aller(avant ? 0 : nb); }
          a.setDirection(avant ? 1 : -1); a.play(); avant = !avant;
          return;
        }
        if (ici >= arrets.length - 1) { ici = 0; aller(0); return; }   // dernier état : retour au début
        var de = arrets[ici], a2 = arrets[++ici];
        if (calme) return aller(a2 - R.debut);
        a.playSegments([de, a2], true);
      }
      el.addEventListener("click", suivant);
      el.addEventListener("keydown", function (e) {
        if (e.key === "Enter" || e.key === " ") { e.preventDefault(); suivant(); }
      });
    } else if (R.mode === "defilement") {
      function suivre() {
        var b = el.getBoundingClientRect(), H = window.innerHeight;
        // 0 quand l'animation entre par le bas de la fenêtre, 1 quand elle sort par le haut
        aller((H - b.top) / (H + b.height) * nb);
      }
      window.addEventListener("scroll", suivre, { passive: true });
      window.addEventListener("resize", suivre);
      suivre();
    } else if (R.mode === "souris") {
      el.addEventListener("mousemove", function (e) {
        var b = el.getBoundingClientRect();
        aller((e.clientX - b.left) / b.width * nb);
      });
    }
  });
})();
)JS");
    if (!r.essai.isEmpty())
        p += r.essai + QLatin1Char('\n');
    p += QStringLiteral("</script>\n</body>\n</html>\n");
    return p;
}

} // namespace motion
