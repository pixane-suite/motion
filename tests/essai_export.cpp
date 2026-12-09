// Essai de l'exportation : une petite animation (carré orange sur fond transparent) exportée dans CHAQUE format du
// catalogue, puis relue avec FFmpeg : taille, nombre d'images, transparence, couleur du centre.
// Usage : essai_export.exe <dossier de sortie> [id du format]
#include "exportation.h"
#include "projet.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/pixdesc.h>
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
    QString codec, pixels, erreur;
};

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
        if (!seul.isEmpty() && f.id != seul)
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
        const bool lin = f.id == "seq_exr";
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
    std::printf("%d formats essayés ; ERREURS : %s\n", essais, erreurs ? QByteArray::number(erreurs).constData() : "aucune");
    return erreurs ? 1 : 0;
}
