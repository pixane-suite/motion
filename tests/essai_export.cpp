// Essai de l'exportation : une petite animation (carré orange sur fond transparent) exportée dans CHAQUE format du
// catalogue, puis relue avec FFmpeg : taille, nombre d'images, transparence, couleur du centre.
// Puis une vidéo avec son (calque vidéo) exportée dans chaque format qui a du son : son présent, durée, niveau,
// image non vide.
// Usage : essai_export.exe <dossier de sortie> [id du format] [vidéo avec son]
#include "exportation.h"
#include "media.h"
#include "rendu.h"
#include "projet.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/channel_layout.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <cmath>
#include <cstdio>

using namespace motion;

struct Lu {
    bool ok = false;
    int w = 0, h = 0, images = 0;
    bool alpha = false;
    QRgb centre = 0;
    double ecart = 0;                   // écart de luminosité dans la 1re image (0 : image unie)
    QString codec, pixels, erreur;
};

struct LuSon {
    bool ok = false;
    double duree = 0;
    float crete = 0;
    QString codec;
};

static LuSon relireSon(const QString &fichier)
{
    LuSon l;
    AVFormatContext *fc = nullptr;
    if (avformat_open_input(&fc, QDir::toNativeSeparators(fichier).toUtf8().constData(), nullptr, nullptr) < 0)
        return l;
    avformat_find_stream_info(fc, nullptr);
    const int si = av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (si < 0) {
        avformat_close_input(&fc);
        return l;
    }
    const AVCodec *dec = avcodec_find_decoder(fc->streams[si]->codecpar->codec_id);
    AVCodecContext *cc = avcodec_alloc_context3(dec);
    avcodec_parameters_to_context(cc, fc->streams[si]->codecpar);
    if (!dec || avcodec_open2(cc, dec, nullptr) < 0) {
        avcodec_free_context(&cc);
        avformat_close_input(&fc);
        return l;
    }
    l.codec = dec->name;
    AVPacket *pkt = av_packet_alloc();
    AVFrame *f = av_frame_alloc();
    SwrContext *swr = nullptr;
    qint64 n = 0;
    int frequence = 0;
    auto recevoir = [&] {
        while (avcodec_receive_frame(cc, f) >= 0) {
            frequence = f->sample_rate;
            n += f->nb_samples;
            if (!swr) {
                AVChannelLayout mono = AV_CHANNEL_LAYOUT_MONO;
                swr_alloc_set_opts2(&swr, &mono, AV_SAMPLE_FMT_FLT, f->sample_rate, &f->ch_layout,
                                    AVSampleFormat(f->format), f->sample_rate, 0, nullptr);
                swr_init(swr);
            }
            QVector<float> t(f->nb_samples + 256);
            uint8_t *d = reinterpret_cast<uint8_t *>(t.data());
            const int m = swr_convert(swr, &d, t.size(), const_cast<const uint8_t **>(f->extended_data), f->nb_samples);
            for (int i = 0; i < m; ++i)
                l.crete = std::max(l.crete, std::abs(t[i]));
            av_frame_unref(f);
        }
    };
    while (av_read_frame(fc, pkt) >= 0) {
        if (pkt->stream_index == si) {
            avcodec_send_packet(cc, pkt);
            recevoir();
        }
        av_packet_unref(pkt);
    }
    avcodec_send_packet(cc, nullptr);
    recevoir();
    l.duree = frequence ? double(n) / frequence : 0;
    l.ok = n > 0;
    swr_free(&swr);
    av_frame_free(&f);
    av_packet_free(&pkt);
    avcodec_free_context(&cc);
    avformat_close_input(&fc);
    return l;
}

static Lu relire(const QString &fichier, bool suite)
{
    Lu l;
    AVFormatContext *fc = nullptr;
    AVDictionary *o = nullptr;
    if (suite)
        av_dict_set(&o, "start_number", "0", 0);
    const QByteArray c = QDir::toNativeSeparators(fichier).toUtf8();
    if (avformat_open_input(&fc, c.constData(), suite ? av_find_input_format("image2") : nullptr, &o) < 0) {
        l.erreur = "ouverture";
        av_dict_free(&o);
        return l;
    }
    av_dict_free(&o);
    avformat_find_stream_info(fc, nullptr);
    const int si = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (si < 0) {
        l.erreur = "pas de vidéo";
        avformat_close_input(&fc);
        return l;
    }
    // VP8 / VP9 : seul le décodeur libvpx lit la transparence (comme les navigateurs)
    const AVCodecID id = fc->streams[si]->codecpar->codec_id;
    const AVCodec *dec = id == AV_CODEC_ID_VP9 ? avcodec_find_decoder_by_name("libvpx-vp9")
                         : id == AV_CODEC_ID_VP8 ? avcodec_find_decoder_by_name("libvpx") : nullptr;
    if (!dec)
        dec = avcodec_find_decoder(id);
    AVCodecContext *cc = avcodec_alloc_context3(dec);
    avcodec_parameters_to_context(cc, fc->streams[si]->codecpar);
    if (!dec || avcodec_open2(cc, dec, nullptr) < 0) {
        l.erreur = "pas de décodeur";
        avcodec_free_context(&cc);
        avformat_close_input(&fc);
        return l;
    }
    l.codec = dec->name;
    AVPacket *pkt = av_packet_alloc();
    AVFrame *f = av_frame_alloc();
    bool premiere = true;
    auto recevoir = [&] {
        while (avcodec_receive_frame(cc, f) >= 0) {
            ++l.images;
            if (premiere) {
                premiere = false;
                l.w = f->width;
                l.h = f->height;
                l.pixels = av_get_pix_fmt_name(AVPixelFormat(f->format));
                const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(AVPixelFormat(f->format));
                l.alpha = d && (d->flags & AV_PIX_FMT_FLAG_ALPHA);
                if (f->format == AV_PIX_FMT_PAL8)
                    l.alpha = true;      // GIF : transparence par une couleur de la palette
                SwsContext *s = sws_getContext(f->width, f->height, AVPixelFormat(f->format), f->width, f->height,
                                               AV_PIX_FMT_BGRA, SWS_BICUBIC, nullptr, nullptr, nullptr);
                if (s) {
                    QImage img(f->width, f->height, QImage::Format_ARGB32);
                    uint8_t *dst[1] = {img.bits()};
                    int pas[1] = {int(img.bytesPerLine())};
                    sws_scale(s, f->data, f->linesize, 0, f->height, dst, pas);
                    sws_freeContext(s);
                    l.centre = img.pixel(f->width / 2, f->height / 2);
                    double s1 = 0, s2 = 0;
                    int nb = 0;
                    for (int y = 0; y < img.height(); y += 4)
                        for (int x = 0; x < img.width(); x += 4) {
                            const double v = qGray(img.pixel(x, y));
                            s1 += v;
                            s2 += v * v;
                            ++nb;
                        }
                    l.ecart = nb ? std::sqrt(std::max(0.0, s2 / nb - (s1 / nb) * (s1 / nb))) : 0;
                }
            }
            av_frame_unref(f);
        }
    };
    while (av_read_frame(fc, pkt) >= 0) {
        if (pkt->stream_index == si) {
            avcodec_send_packet(cc, pkt);
            recevoir();
        }
        av_packet_unref(pkt);
    }
    avcodec_send_packet(cc, nullptr);
    recevoir();
    l.ok = l.images > 0;
    av_frame_free(&f);
    av_packet_free(&pkt);
    avcodec_free_context(&cc);
    avformat_close_input(&fc);
    return l;
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString sortie = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("export");
    const QString seul = argc > 2 ? QString::fromLatin1(argv[2]) : QString();
    QDir().mkpath(sortie);

    Projet p;
    Composition c;
    c.id = "comp";
    c.nom = "Essai export";
    c.largeur = 320;
    c.hauteur = 180;
    c.ips = 25;
    c.duree = 1;
    c.fond = QColor(0, 0, 0, 0);
    Calque carre = nouveauCalque(Genre::Forme, c);
    carre.taille_forme.valeur = {120, 120};
    carre.couleur = QColor(240, 106, 42);
    carre.rotation.ajouterCle(0, {0});
    carre.rotation.ajouterCle(1, {90});
    c.calques = {carre};
    p.compositions = {c};
    p.active = c.id;

    int erreurs = 0, essais = 0;
    for (const FormatExport &f : formatsExport()) {
        if ((!seul.isEmpty() && f.id != seul) || f.genre == GenreExport::Son)
            continue;
        ++essais;
        ReglagesExport r;
        r.format = f.id;
        r.fichier = nomPropose(sortie + "/" + f.id, c.nom, f);
        QDir(sortie + "/" + f.id).removeRecursively();
        QElapsedTimer chrono;
        chrono.start();
        const ResultatExport res = exporter(p, r, nullptr);
        const qint64 ms = chrono.elapsed();
        if (!res.ok) {
            std::printf("ÉCHEC %-18s export : %s\n", qPrintable(f.id), qPrintable(QString(res.erreur).replace('\n', " | ")));
            ++erreurs;
            continue;
        }
        const bool suite = f.genre == GenreExport::Images;
        QString lu = r.fichier;
        if (suite)
            lu = QFileInfo(r.fichier).absoluteDir().filePath("Essai export_%05d." + f.extension);
        const Lu l = relire(lu, suite);
        const bool alphaVoulu = !f.formatsAlpha.isEmpty();
        // centre : carré orange (le carré tourne autour du centre, le centre reste orange)
        // OpenEXR : couleurs linéaires (240, 106, 42 en sRGB = 222, 37, 6 en linéaire)
        const bool lin = f.id.startsWith("seq_exr");
        const int dr = std::abs(qRed(l.centre) - (lin ? 222 : 240)), dg = std::abs(qGreen(l.centre) - (lin ? 37 : 106)),
                  db = std::abs(qBlue(l.centre) - (lin ? 6 : 42));
        const bool couleur = dr < 20 && dg < 20 && db < 24;
        const int wAttendu = f.pair ? 320 : 320, hAttendu = 180;
        const bool ok = l.ok && l.w == wAttendu && l.h == hAttendu && l.images >= 24 && l.images <= 26 &&
                        (!alphaVoulu || l.alpha) && couleur;
        const qint64 taille = suite ? QFileInfo(QFileInfo(r.fichier).absoluteDir().filePath("Essai export_00000." + f.extension)).size()
                                    : QFileInfo(r.fichier).size();
        std::printf("%s %-18s %-12s -> %-10s %-12s %dx%d %2d img %s centre %3d,%3d,%3d  %lld Ko  %lld ms %s\n",
                    ok ? "ok   " : "ÉCHEC", qPrintable(f.id), qPrintable(res.encodeur), qPrintable(l.codec),
                    qPrintable(l.pixels), l.w, l.h, l.images, l.alpha ? "alpha" : "     ", qRed(l.centre),
                    qGreen(l.centre), qBlue(l.centre), taille / 1024, ms, qPrintable(l.erreur));
        if (!ok)
            ++erreurs;
    }
    // ---- couleurs profondes : OpenEXR d'une composition 32 bits (au-delà du blanc), PNG 16 bits d'une composition 16 bits
    {
        // valeur rouge (0..1, ou plus) du pixel du milieu de la 1re image, lue telle quelle (plans flottants, 16 bits)
        auto valeurCentre = [](const QString &fichier) -> double {
            AVFormatContext *fc = nullptr;
            const QByteArray c = QDir::toNativeSeparators(fichier).toUtf8();
            if (avformat_open_input(&fc, c.constData(), nullptr, nullptr) < 0)
                return -1;
            avformat_find_stream_info(fc, nullptr);
            const int si = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
            const AVCodec *dec = si >= 0 ? avcodec_find_decoder(fc->streams[si]->codecpar->codec_id) : nullptr;
            AVCodecContext *cc = avcodec_alloc_context3(dec);
            double v = -1;
            if (dec && avcodec_parameters_to_context(cc, fc->streams[si]->codecpar) >= 0 && avcodec_open2(cc, dec, nullptr) >= 0) {
                AVPacket *pkt = av_packet_alloc();
                AVFrame *f = av_frame_alloc();
                while (v < 0 && av_read_frame(fc, pkt) >= 0) {
                    if (pkt->stream_index == si && avcodec_send_packet(cc, pkt) >= 0 && avcodec_receive_frame(cc, f) >= 0) {
                        const int x = f->width / 2, y = f->height / 2;
                        if (f->format == AV_PIX_FMT_GBRPF32LE || f->format == AV_PIX_FMT_GBRAPF32LE)
                            v = reinterpret_cast<const float *>(f->data[2] + y * f->linesize[2])[x];   // plan rouge
                        else if (f->format == AV_PIX_FMT_RGBA64BE || f->format == AV_PIX_FMT_RGB48BE) {
                            const int n = f->format == AV_PIX_FMT_RGBA64BE ? 4 : 3;
                            const uint8_t *q = f->data[0] + y * f->linesize[0] + x * n * 2;
                            v = ((q[0] << 8) | q[1]) / 65535.0;
                        }
                        av_frame_unref(f);
                    }
                    av_packet_unref(pkt);
                }
                av_frame_free(&f);
                av_packet_free(&pkt);
            }
            avcodec_free_context(&cc);
            avformat_close_input(&fc);
            return v;
        };
        auto compo = [](int prof, bool deuxBlancs) {
            Projet pj;
            Composition cc;
            cc.id = QStringLiteral("prof");
            cc.nom = QStringLiteral("Profondeur");
            cc.largeur = 64;
            cc.hauteur = 36;
            cc.ips = 25;
            cc.duree = 0.04;
            cc.fond = Qt::black;
            cc.profondeur = prof;
            Calque b1 = nouveauCalque(Genre::Couleur, cc);
            b1.couleur = deuxBlancs ? QColor(Qt::white) : QColor(1, 1, 1);
            b1.largeur = 64;
            b1.hauteur = 36;
            b1.ancrage.valeur = {32, 18};
            b1.position.valeur = {32, 18};
            if (!deuxBlancs)
                b1.opacite.valeur = {50};
            Calque b2 = b1;
            b2.id = QStringLiteral("b2");
            b2.fusion = Fusion::Addition;
            cc.calques = deuxBlancs ? QVector<Calque>{b2, b1} : QVector<Calque>{b1};
            pj.compositions = {cc};
            pj.active = cc.id;
            return pj;
        };
        auto exporterUne = [&](const Projet &pj, const QString &format, const QString &ext) {
            ReglagesExport r;
            r.format = format;
            r.alpha = false;   // fond noir de la composition (sinon transparent : couleur non prémultipliée)
            const QString dos = sortie + QStringLiteral("/profondeur_") + format + QString::number(pj.compositions[0].profondeur);
            QDir(dos).removeRecursively();
            QDir().mkpath(dos);
            r.fichier = dos + QStringLiteral("/p_00000.") + ext;
            const ResultatExport res = exporter(pj, r, nullptr);
            return res.ok ? valeurCentre(dos + QStringLiteral("/p_00000.") + ext) : -2.0;
        };
        const double e32 = exporterUne(compo(32, true), QStringLiteral("seq_exr"), QStringLiteral("exr"));
        const double e8 = exporterUne(compo(8, true), QStringLiteral("seq_exr"), QStringLiteral("exr"));
        const double p16 = exporterUne(compo(16, false), QStringLiteral("seq_png16"), QStringLiteral("png"));
        const double p8 = exporterUne(compo(8, false), QStringLiteral("seq_png16"), QStringLiteral("png"));
        // blanc + blanc = 2 (sRGB) = 4,95 en linéaire ; 0,5 / 255 = 128 / 65535 en 16 bits
        const bool ok = e32 > 4.5 && e32 < 5.4 && std::abs(e8 - 1.0) < 0.01 && std::abs(p16 * 65535 - 128) < 4 && (p8 * 65535 < 1 || p8 * 65535 > 250);
        std::printf("%s couleurs profondes : EXR 32 bits %.3f (8 bits %.3f) ; PNG 16 bits %.0f/65535 (8 bits %.0f)\n", ok ? "ok   " : "ÉCHEC",
                    e32, e8, p16 * 65535, p8 * 65535);
        if (!ok)
            ++erreurs;
    }
    // ---- 2e partie : une vidéo avec son, en calque vidéo
    const QString video = argc > 3 ? QString::fromLocal8Bit(argv[3]) : QStringLiteral("D:/dev-pixane/essais/essai_son.mp4");
    const InfoMedia info = lireInfos(video);
    if (!info.ok || !info.video || !info.audio) {
        std::printf("ÉCHEC vidéo d'essai illisible ou sans son : %s\n", qPrintable(video));
        ++erreurs;
    } else {
        std::printf("vidéo d'essai : %dx%d, %.2f s, %.2f i/s, son : %s\n", info.largeur, info.hauteur, info.duree,
                    info.ips, info.audio ? "oui" : "non");
        Projet pv;
        Composition cv;
        cv.id = "video";
        cv.nom = "Essai son";
        cv.largeur = 320;
        cv.hauteur = 180;
        cv.ips = 25;
        cv.duree = std::min(2.0, info.duree);
        Calque k = nouveauCalque(Genre::Video, cv);
        k.fichier = video;
        k.largeur = info.largeur;
        k.hauteur = info.hauteur;
        k.ancrage.valeur = {info.largeur / 2.0, info.hauteur / 2.0};
        const double e = std::min(320.0 / info.largeur, 180.0 / info.hauteur) * 100;
        k.echelle.valeur = {e, e};
        k.debut = 0;
        k.entree = 0;
        k.sortie = cv.duree;
        cv.calques = {k};
        pv.compositions = {cv};
        pv.active = cv.id;
        pv.medias.append({"m1", video, "video", info.largeur, info.hauteur, info.duree, info.ips, true});
        Videos sourceVideo;
        const QImage s0 = sourceVideo.image(video, 0.0);
        const QRgb attendu = s0.isNull() ? 0 : s0.pixel(s0.width() / 2, s0.height() / 2);
        for (const FormatExport &f : formatsExport()) {
            if ((!seul.isEmpty() && f.id != seul) || f.encodeurSon.isEmpty())
                continue;
            ++essais;
            ReglagesExport r;
            r.format = f.id;
            r.fichier = nomPropose(sortie + "/son_" + f.id, cv.nom, f);
            QDir(sortie + "/son_" + f.id).removeRecursively();
            const ResultatExport res = exporter(pv, r, nullptr);
            if (!res.ok) {
                std::printf("ÉCHEC son %-14s export : %s\n", qPrintable(f.id), qPrintable(QString(res.erreur).replace('\n', " | ")));
                ++erreurs;
                continue;
            }
            const LuSon ls = relireSon(r.fichier);
            bool ok = ls.ok && std::abs(ls.duree - cv.duree) < 0.08 && ls.crete > 0.01;
            QString img;
            if (f.genre != GenreExport::Son) {
                const Lu l = relire(r.fichier, false);
                // centre de l'image exportée = centre de la vidéo source
                const bool couleur = std::abs(qRed(l.centre) - qRed(attendu)) < 14 &&
                                     std::abs(qGreen(l.centre) - qGreen(attendu)) < 14 &&
                                     std::abs(qBlue(l.centre) - qBlue(attendu)) < 14;
                ok = ok && l.ok && l.images >= 49 && l.images <= 51 && couleur;
                img = QStringLiteral("%1 img, centre %2,%3,%4").arg(l.images).arg(qRed(l.centre)).arg(qGreen(l.centre))
                          .arg(qBlue(l.centre));
            }
            std::printf("%s son %-14s %-26s -> %-10s %.3f s  crête %.2f  %s  %lld Ko\n", ok ? "ok   " : "ÉCHEC",
                        qPrintable(f.id), qPrintable(res.encodeur), qPrintable(ls.codec), ls.duree, ls.crete,
                        qPrintable(img), QFileInfo(r.fichier).size() / 1024);
            if (!ok)
                ++erreurs;
        }
        // image du calque vidéo au milieu : même chose que la vidéo elle-même (décodage juste à chaque temps)
        Videos v;
        const QImage a = v.image(video, 1.0), b = v.image(video, 0.2), c2 = v.image(video, 1.0);
        const bool memes = !a.isNull() && a == c2 && a != b;
        std::printf("%s images de la vidéo par temps (avant / arrière)\n", memes ? "ok   " : "ÉCHEC");
        if (!memes)
            ++erreurs;
        // ---- temps : vitesse, lecture inversée, image figée, remappage (image et son)
        {
            auto verifierTemps = [&](bool ok, const char *quoi) {
                std::printf("%s temps : %s\n", ok ? "ok   " : "ÉCHEC", quoi);
                if (!ok)
                    ++erreurs;
            };
            Rendu rn, rm;
            auto avec = [&](auto modifier) {
                Projet q = pv;
                modifier(q.compositions[0].calques[0]);
                return q;
            };
            auto image = [&](Rendu &r, const Projet &q, double t) { return r.image(q, q.compositions[0], t); };
            const Projet vite = avec([](Calque &c) { c.vitesse = 200; });
            verifierTemps(image(rm, vite, 0.5) == image(rn, pv, 1.0) && image(rm, vite, 0.8) == image(rn, pv, 1.6),
                          "vitesse 200 % = image au double du temps");
            const Projet lent = avec([](Calque &c) { c.vitesse = 50; });
            verifierTemps(image(rm, lent, 1.6) == image(rn, pv, 0.8), "vitesse 50 % = image à la moitié du temps");
            const Projet inv = avec([](Calque &c) { c.inverse = true; });
            const Calque &ki = inv.compositions[0].calques[0];
            verifierTemps(image(rm, inv, 0.3) == image(rn, pv, ki.tempsSource(0.3)) && ki.tempsSource(0.3) > 1.6,
                          "lecture inversée = image du temps miroir");
            const Projet fige = avec([](Calque &c) { c.remappage = true; c.temps = Propriete{QStringLiteral("temps"), {1.2}}; });
            verifierTemps(image(rm, fige, 0.1) == image(rn, pv, 1.2) && image(rm, fige, 1.9) == image(rn, pv, 1.2),
                          "image figée = même image partout");
            const Projet remap = avec([](Calque &c) {
                c.remappage = true;
                c.temps.ajouterCle(0, {0});
                c.temps.ajouterCle(2, {1});
            });
            verifierTemps(image(rm, remap, 1.0) == image(rn, pv, 0.5), "remappage (0 s -> 0 s, 2 s -> 1 s) à 1 s = 0,5 s");
            // enregistré puis relu : mêmes réglages
            const Projet relu = Projet::depuisJson(remap.versJson());
            const Calque &kr = relu.compositions[0].calques[0];
            const Projet relu2 = Projet::depuisJson(avec([](Calque &c) { c.vitesse = 75; c.inverse = true; }).versJson());
            verifierTemps(kr.remappage && kr.temps.cles.size() == 2 && relu2.compositions[0].calques[0].vitesse == 75 &&
                              relu2.compositions[0].calques[0].inverse,
                          "réglages gardés dans le projet");
            // son à 200 % : chaque échantillon = celui de la source au double du temps
            sonDe(video);
            std::vector<float> s2(2 * 480), s1(2 * 960);
            mixerSon(vite, vite.compositions[0], 0.5, 480, s2.data());
            mixerSon(pv, pv.compositions[0], 1.0, 960, s1.data());
            double ecart = 0, crete = 0;
            for (int i = 0; i < 480; ++i) {
                ecart = std::max(ecart, double(std::abs(s2[2 * i] - s1[4 * i])));
                crete = std::max(crete, double(std::abs(s1[4 * i])));
            }
            verifierTemps(ecart < 1e-5 && crete > 0.01, "son à 200 % = source au double du temps");
            // son à l'envers : échantillon au temps miroir
            std::vector<float> si(2 * 4800);
            mixerSon(inv, inv.compositions[0], 0.5, 4800, si.data());
            const auto brut = sonDe(video);
            double ec2 = 0;
            for (int i = 0; i < 4800; i += 7) {
                const double pos = ki.tempsSource(0.5 + double(i) / FREQUENCE_SON) * FREQUENCE_SON;
                const qsizetype q = qsizetype(std::floor(pos));
                const double f = pos - double(q);
                const double attendu = (*brut)[2 * q] + ((*brut)[2 * q + 2] - (*brut)[2 * q]) * f;
                ec2 = std::max(ec2, std::abs(si[2 * i] - attendu));
            }
            verifierTemps(ec2 < 1e-3, "son à l'envers = source lue à rebours");
            image(rm, vite, 0.5).save(sortie + "/temps_vitesse.png");
        }
        // images à regarder : la source et la composition rendue
        v.image(video, 0.0).save(sortie + "/video_0s.png");
        a.save(sortie + "/video_1s.png");
        Rendu rendu;
        rendu.image(pv, cv, 0.0).save(sortie + "/comp_0s.png");
        rendu.image(pv, cv, 1.0).save(sortie + "/comp_1s.png");
    }

    std::printf("%d formats essayés ; ERREURS : %s\n", essais, erreurs ? QByteArray::number(erreurs).constData() : "aucune");
    return erreurs ? 1 : 0;
}
