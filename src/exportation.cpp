#include "exportation.h"

#include "rendu.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QRegularExpression>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavfilter/avfilter.h>
#include <libavfilter/buffersink.h>
#include <libavfilter/buffersrc.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cmath>
#include <memory>

namespace motion {

static QString tr(const char *s)
{
    return QCoreApplication::translate("motion", s);
}

// ================================================================== catalogue
namespace {

using O = QVector<QPair<QString, QString>>;
const QStringList H264 = {"h264_nvenc", "h264_amf", "h264_qsv", "h264_mf", "libopenh264"};
const QStringList H265 = {"hevc_nvenc", "hevc_amf", "hevc_qsv", "hevc_mf"};
const QStringList AV1 = {"av1_nvenc", "av1_amf", "av1_qsv", "libsvtav1"};
const QStringList YUV420 = {"yuv420p", "nv12"};

} // namespace

const QVector<FormatExport> &formatsExport()
{
    static const QVector<FormatExport> l = {
        // ---- partager
        {"mp4_h264", N_("MP4 — H.264"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("Lu partout : sites, réseaux sociaux, téléphones, télévisions. Calculé par la carte graphique si possible."),
         GenreExport::Video, "mp4", "mp4", H264, YUV420, {}, true, "aac", {}},
        {"mp4_h265", N_("MP4 — H.265 (HEVC)"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("Environ deux fois plus léger que le H.264 à qualité égale ; lu par les appareils récents."),
         GenreExport::Video, "mp4", "mp4", H265, YUV420, {}, true, "aac", {{"tag", "hvc1"}}},
        {"mp4_h265_10", N_("MP4 — H.265 10 bits"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("H.265 en 10 bits : dégradés et ciels sans marches visibles."),
         GenreExport::Video, "mp4", "mp4", H265, {"p010le", "yuv420p10le"}, {}, true, "aac", {{"tag", "hvc1"}}},
        {"mp4_av1", N_("MP4 — AV1"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("Le plus léger à qualité égale ; plus long à calculer sans carte graphique récente."),
         GenreExport::Video, "mp4", "mp4", AV1, YUV420, {}, true, "aac", {}},
        {"mov_h264", N_("MOV — H.264"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("H.264 dans un fichier QuickTime (.mov), pour les appareils Apple."),
         GenreExport::Video, "mov", "mov", H264, YUV420, {}, true, "aac", {}},
        {"mkv_h264", N_("MKV — H.264"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("H.264 dans un fichier Matroska (.mkv)."),
         GenreExport::Video, "mkv", "matroska", H264, YUV420, {}, true, "aac", {}},
        {"mkv_h265", N_("MKV — H.265 (HEVC)"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("H.265 dans un fichier Matroska (.mkv)."),
         GenreExport::Video, "mkv", "matroska", H265, YUV420, {}, true, "aac", {}},
        {"ts_h264", N_("MPEG-TS — H.264"), N_("Partager (YouTube, réseaux sociaux, téléphones)"),
         N_("Flux de diffusion (.ts), pour la télévision et les boîtiers."),
         GenreExport::Video, "ts", "mpegts", H264, YUV420, {}, true, "aac", {}},
        // ---- web avec transparence
        {"webm_vp9", N_("WebM — VP9"), N_("Web (avec transparence possible)"),
         N_("Pour les sites : léger, et garde la transparence (titres et logos animés sur une page)."),
         GenreExport::Video, "webm", "webm", {"libvpx-vp9"}, {"yuv420p"}, {"yuva420p"}, true, "libopus", {}},
        {"webm_vp8", N_("WebM — VP8"), N_("Web (avec transparence possible)"),
         N_("Ancien format du web, lu par les navigateurs plus anciens ; garde la transparence."),
         GenreExport::Video, "webm", "webm", {"libvpx"}, {"yuv420p"}, {"yuva420p"}, true, "libopus", {}},
        {"webm_av1", N_("WebM — AV1"), N_("Web (avec transparence possible)"),
         N_("AV1 dans un fichier WebM, pour les sites (sans transparence)."),
         GenreExport::Video, "webm", "webm", {"libsvtav1"}, YUV420, {}, true, "libopus", {}},
        // ---- montage
        {"mov_prores_proxy", N_("ProRes 422 Proxy"), N_("Montage (qualité maximale)"),
         N_("Copie légère pour monter sur un ordinateur modeste."),
         GenreExport::Video, "mov", "mov", {"prores_ks"}, {"yuv422p10le"}, {}, false, "pcm_s24le", {{"profile", "0"}, {"vendor", "apl0"}}},
        {"mov_prores_lt", N_("ProRes 422 LT"), N_("Montage (qualité maximale)"),
         N_("Très bonne qualité, fichiers moyens."),
         GenreExport::Video, "mov", "mov", {"prores_ks"}, {"yuv422p10le"}, {}, false, "pcm_s24le", {{"profile", "1"}, {"vendor", "apl0"}}},
        {"mov_prores_422", N_("ProRes 422"), N_("Montage (qualité maximale)"),
         N_("Qualité de montage professionnelle."),
         GenreExport::Video, "mov", "mov", {"prores_ks"}, {"yuv422p10le"}, {}, false, "pcm_s24le", {{"profile", "2"}, {"vendor", "apl0"}}},
        {"mov_prores_hq", N_("ProRes 422 HQ"), N_("Montage (qualité maximale)"),
         N_("Qualité maximale en 4:2:2, sans perte visible."),
         GenreExport::Video, "mov", "mov", {"prores_ks"}, {"yuv422p10le"}, {}, false, "pcm_s24le", {{"profile", "3"}, {"vendor", "apl0"}}},
        {"mov_prores_4444", N_("ProRes 4444 (transparence)"), N_("Montage (qualité maximale)"),
         N_("Le format des titres et animations à poser sur une vidéo : toutes les couleurs et la transparence."),
         GenreExport::Video, "mov", "mov", {"prores_ks"}, {"yuv444p10le"}, {"yuva444p10le"}, false, "pcm_s24le",
         {{"profile", "4"}, {"vendor", "apl0"}, {"alpha_bits", "16"}}},
        {"mov_prores_4444xq", N_("ProRes 4444 XQ (transparence)"), N_("Montage (qualité maximale)"),
         N_("Comme le 4444, avec encore plus de détails (fichiers très gros)."),
         GenreExport::Video, "mov", "mov", {"prores_ks"}, {"yuv444p10le"}, {"yuva444p10le"}, false, "pcm_s24le",
         {{"profile", "5"}, {"vendor", "apl0"}, {"alpha_bits", "16"}}},
        {"mov_dnxhr_lb", N_("DNxHR LB"), N_("Montage (qualité maximale)"),
         N_("Copie légère pour le montage (8 bits)."),
         GenreExport::Video, "mov", "mov", {"dnxhd"}, {"yuv422p"}, {}, false, "pcm_s24le", {{"profile", "dnxhr_lb"}}},
        {"mov_dnxhr_sq", N_("DNxHR SQ"), N_("Montage (qualité maximale)"),
         N_("Qualité standard de montage (8 bits)."),
         GenreExport::Video, "mov", "mov", {"dnxhd"}, {"yuv422p"}, {}, false, "pcm_s24le", {{"profile", "dnxhr_sq"}}},
        {"mov_dnxhr_hq", N_("DNxHR HQ"), N_("Montage (qualité maximale)"),
         N_("Haute qualité de montage (8 bits)."),
         GenreExport::Video, "mov", "mov", {"dnxhd"}, {"yuv422p"}, {}, false, "pcm_s24le", {{"profile", "dnxhr_hq"}}},
        {"mov_dnxhr_hqx", N_("DNxHR HQX (10 bits)"), N_("Montage (qualité maximale)"),
         N_("Haute qualité en 10 bits, pour l'étalonnage."),
         GenreExport::Video, "mov", "mov", {"dnxhd"}, {"yuv422p10le"}, {}, false, "pcm_s24le", {{"profile", "dnxhr_hqx"}}},
        {"mov_dnxhr_444", N_("DNxHR 444 (10 bits)"), N_("Montage (qualité maximale)"),
         N_("Toutes les couleurs en 10 bits."),
         GenreExport::Video, "mov", "mov", {"dnxhd"}, {"yuv444p10le"}, {}, false, "pcm_s24le", {{"profile", "dnxhr_444"}}},
        {"mxf_dnxhr_hq", N_("MXF — DNxHR HQ"), N_("Montage (qualité maximale)"),
         N_("DNxHR dans un fichier MXF, pour les chaînes de télévision et les stations de montage."),
         GenreExport::Video, "mxf", "mxf", {"dnxhd"}, {"yuv422p"}, {}, false, "pcm_s24le", {{"profile", "dnxhr_hq"}}},
        {"mov_cineform", N_("CineForm (transparence)"), N_("Montage (qualité maximale)"),
         N_("Format de montage rapide à lire, garde la transparence."),
         GenreExport::Video, "mov", "mov", {"cfhd"}, {"yuv422p10le"}, {"gbrap12le"}, false, "pcm_s24le", {}},
        {"mov_qtrle", N_("QuickTime Animation (transparence)"), N_("Montage (qualité maximale)"),
         N_("Sans perte, avec transparence, accepté par presque tous les logiciels de montage."),
         GenreExport::Video, "mov", "mov", {"qtrle"}, {"rgb24"}, {"argb"}, false, "pcm_s16le", {}, false},
        {"mov_png", N_("MOV — PNG (transparence)"), N_("Montage (qualité maximale)"),
         N_("Images PNG dans un .mov : sans perte, avec transparence."),
         GenreExport::Video, "mov", "mov", {"png"}, {"rgb24"}, {"rgba"}, false, "pcm_s16le", {}, false},
        // ---- sans perte
        {"mkv_ffv1", N_("FFV1 (sans perte)"), N_("Sans perte (archives)"),
         N_("Archivage sans aucune perte, avec transparence ; fichiers gros."),
         GenreExport::Video, "mkv", "matroska", {"ffv1"}, {"bgr0", "gbrp"}, {"bgra", "gbrap"}, false, "flac",
         {{"level", "3"}, {"slicecrc", "1"}}, false},
        {"avi_utvideo", N_("Ut Video (sans perte)"), N_("Sans perte (archives)"),
         N_("Sans perte et rapide, avec transparence."),
         GenreExport::Video, "avi", "avi", {"utvideo"}, {"gbrp"}, {"gbrap"}, false, "pcm_s16le", {}},
        {"avi_magicyuv", N_("MagicYUV (sans perte)"), N_("Sans perte (archives)"),
         N_("Sans perte et très rapide, avec transparence."),
         GenreExport::Video, "avi", "avi", {"magicyuv"}, {"gbrp"}, {"gbrap"}, false, "pcm_s16le", {}},
        {"avi_huffyuv", N_("HuffYUV (sans perte)"), N_("Sans perte (archives)"),
         N_("Ancien format sans perte, lu par beaucoup de logiciels ; avec transparence."),
         GenreExport::Video, "avi", "avi", {"huffyuv"}, {"rgb24"}, {"bgra"}, false, "pcm_s16le", {}},
        {"avi_brut", N_("AVI non compressé"), N_("Sans perte (archives)"),
         N_("Images brutes, sans aucun calcul : énorme, mais lu partout. Avec transparence."),
         GenreExport::Video, "avi", "avi", {"rawvideo"}, {"bgr24"}, {"bgra"}, false, "pcm_s16le", {}, false},
        {"mov_v210", N_("MOV non compressé 10 bits"), N_("Sans perte (archives)"),
         N_("Vidéo 10 bits 4:2:2 brute (v210), pour les stations de montage."),
         GenreExport::Video, "mov", "mov", {"v210"}, {"yuv422p10le"}, {}, false, "pcm_s24le", {}},
        // ---- anciens formats
        {"mpg_mpeg2", N_("MPEG-2 (DVD)"), N_("Anciens formats"),
         N_("Pour graver un DVD vidéo ou les anciens lecteurs de salon."),
         GenreExport::Video, "mpg", "vob", {"mpeg2video"}, {"yuv420p"}, {}, true, "mp2", {}},
        {"avi_mpeg4", N_("AVI — MPEG-4 (Xvid)"), N_("Anciens formats"),
         N_("Pour les anciens lecteurs DivX / Xvid."),
         GenreExport::Video, "avi", "avi", {"mpeg4"}, {"yuv420p"}, {}, true, "libmp3lame", {{"tag", "XVID"}}},
        {"avi_mjpeg", N_("AVI — Motion JPEG"), N_("Anciens formats"),
         N_("Chaque image en JPEG : simple, lu par les vieux logiciels et appareils."),
         GenreExport::Video, "avi", "avi", {"mjpeg"}, {"yuvj422p", "yuvj420p"}, {}, true, "pcm_s16le", {}},
        {"wmv", N_("WMV (Windows Media)"), N_("Anciens formats"),
         N_("Pour les anciens PC Windows et PowerPoint."),
         GenreExport::Video, "wmv", "asf", {"wmv2"}, {"yuv420p"}, {}, true, "wmav2", {}},
        // ---- animations pour le web
        {"gif", N_("GIF animé"), N_("Animation pour le web et les messages"),
         N_("Lu partout (messageries, forums) ; 256 couleurs, transparence tout ou rien. Pour les petites animations."),
         GenreExport::Animation, "gif", "gif", {"gif"}, {"pal8"}, {"pal8"}, false, {}, {}, false},
        {"apng", N_("PNG animé (APNG)"), N_("Animation pour le web et les messages"),
         N_("Comme un GIF, mais toutes les couleurs et une vraie transparence ; lu par les navigateurs."),
         GenreExport::Animation, "png", "apng", {"apng"}, {"rgb24"}, {"rgba"}, false, {}, {{"plays", "0"}}, false},
        {"webp_anim", N_("WebP animé"), N_("Animation pour le web et les messages"),
         N_("Plus léger qu'un GIF, toutes les couleurs et la transparence ; lu par les navigateurs."),
         GenreExport::Animation, "webp", "webp", {"libwebp_anim", "libwebp"}, {"yuv420p"}, {"yuva420p"}, true, {}, {{"loop", "0"}}, false},
        {"avif_anim", N_("AVIF animé"), N_("Animation pour le web et les messages"),
         N_("Le plus léger pour le web (navigateurs récents)."),
         GenreExport::Animation, "avif", "avif", {"libsvtav1"}, {"yuv420p"}, {}, true, {}, {}},
        // ---- suites d'images
        {"seq_png", N_("Suite PNG"), N_("Suite d'images (une image par fichier)"),
         N_("Une image PNG par image de l'animation, avec transparence. Le plus sûr pour passer à un autre logiciel."),
         GenreExport::Images, "png", "image2", {"png"}, {"rgb24"}, {"rgba"}, false, {}, {}, false},
        {"seq_png16", N_("Suite PNG 16 bits"), N_("Suite d'images (une image par fichier)"),
         N_("PNG en 16 bits par couleur, avec transparence."),
         GenreExport::Images, "png", "image2", {"png"}, {"rgb48be"}, {"rgba64be"}, false, {}, {}, false},
        {"seq_jpg", N_("Suite JPEG"), N_("Suite d'images (une image par fichier)"),
         N_("Images légères, sans transparence."),
         GenreExport::Images, "jpg", "image2", {"mjpeg"}, {"yuvj444p"}, {}, true, {}, {}, false},
        {"seq_tiff", N_("Suite TIFF"), N_("Suite d'images (une image par fichier)"),
         N_("Pour l'impression et les logiciels de photo, avec transparence."),
         GenreExport::Images, "tif", "image2", {"tiff"}, {"rgb24"}, {"rgba"}, false, {}, {}, false},
        {"seq_tiff16", N_("Suite TIFF 16 bits"), N_("Suite d'images (une image par fichier)"),
         N_("TIFF en 16 bits par couleur, avec transparence."),
         GenreExport::Images, "tif", "image2", {"tiff"}, {"rgb48le"}, {"rgba64le"}, false, {}, {}, false},
        {"seq_exr", N_("Suite OpenEXR"), N_("Suite d'images (une image par fichier)"),
         N_("Images en nombres à virgule (couleurs linéaires), avec transparence : pour les effets spéciaux."),
         GenreExport::Images, "exr", "image2", {"exr"}, {"gbrpf32le"}, {"gbrapf32le"}, false, {}, {}, false},
        {"seq_dpx", N_("Suite DPX (10 bits)"), N_("Suite d'images (une image par fichier)"),
         N_("Format du cinéma et de l'étalonnage."),
         GenreExport::Images, "dpx", "image2", {"dpx"}, {"gbrp10le", "rgb48le"}, {"rgba64le"}, false, {}, {}, false},
        {"seq_tga", N_("Suite TGA"), N_("Suite d'images (une image par fichier)"),
         N_("Ancien format des jeux et de la 3D, avec transparence."),
         GenreExport::Images, "tga", "image2", {"targa"}, {"bgr24"}, {"bgra"}, false, {}, {}, false},
        {"seq_bmp", N_("Suite BMP"), N_("Suite d'images (une image par fichier)"),
         N_("Images Windows brutes."),
         GenreExport::Images, "bmp", "image2", {"bmp"}, {"bgr24"}, {"bgra"}, false, {}, {}, false},
        {"seq_webp", N_("Suite WebP"), N_("Suite d'images (une image par fichier)"),
         N_("Images légères pour le web, avec transparence."),
         GenreExport::Images, "webp", "image2", {"libwebp"}, {"yuv420p"}, {"yuva420p"}, true, {}, {}, false},
        {"seq_qoi", N_("Suite QOI"), N_("Suite d'images (une image par fichier)"),
         N_("Sans perte et très rapide, avec transparence."),
         GenreExport::Images, "qoi", "image2", {"qoi"}, {"rgb24"}, {"rgba"}, false, {}, {}, false},
        {"seq_jp2", N_("Suite JPEG 2000"), N_("Suite d'images (une image par fichier)"),
         N_("Format du cinéma numérique, avec transparence."),
         GenreExport::Images, "jp2", "image2", {"jpeg2000"}, {"rgb24"}, {"rgba"}, false, {}, {}, false},
    };
    return l;
}

const FormatExport *formatExport(const QString &id)
{
    for (const FormatExport &f : formatsExport())
        if (f.id == id)
            return &f;
    return nullptr;
}

QJsonObject ReglagesExport::versJson() const
{
    return {{"format", format}, {"fichier", fichier}, {"composition", composition}, {"debut", debut}, {"fin", fin},
            {"echelle", echelle}, {"qualite", qualite}, {"alpha", alpha}, {"son", son}};
}

ReglagesExport ReglagesExport::depuisJson(const QJsonObject &o)
{
    ReglagesExport r;
    r.format = o["format"].toString(r.format);
    r.fichier = o["fichier"].toString();
    r.composition = o["composition"].toString();
    r.debut = o["debut"].toDouble();
    r.fin = o["fin"].toDouble(-1);
    r.echelle = o["echelle"].toDouble(1);
    r.qualite = o["qualite"].toInt(80);
    r.alpha = o["alpha"].toBool(true);
    r.son = o["son"].toBool(true);
    return r;
}

QString nomPropose(const QString &dossier, const QString &nomComp, const FormatExport &f)
{
    QString nom = nomComp;
    nom.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    if (f.genre == GenreExport::Images)
        return QDir(dossier).filePath(QStringLiteral("%1_00000.%2").arg(nom, f.extension));
    return QDir(dossier).filePath(nom + QLatin1Char('.') + f.extension);
}

int nombreImages(const Composition &c, const ReglagesExport &r)
{
    const double fin = r.fin < 0 ? c.duree : std::min(r.fin, c.duree);
    const qint64 a = qint64(std::floor(r.debut * c.ips + 0.5)), b = qint64(std::floor(fin * c.ips + 0.5));
    return int(std::max<qint64>(1, b - a));
}

// ================================================================== encodage
namespace {

QString erreurAv(int e)
{
    char t[AV_ERROR_MAX_STRING_SIZE] = {};
    av_strerror(e, t, sizeof t);
    return QString::fromUtf8(t);
}

AVRational cadence(double ips)
{
    for (const auto &[v, num, den] : {std::tuple{23.976, 24000, 1001}, std::tuple{29.97, 30000, 1001},
                                      std::tuple{59.94, 60000, 1001}, std::tuple{47.952, 48000, 1001},
                                      std::tuple{119.88, 120000, 1001}})
        if (std::abs(ips - v) < 0.01)
            return {num, den};
    return av_d2q(ips, 100000);
}

// premier format de pixels voulu que l'encodeur accepte
AVPixelFormat choisirPixels(const AVCodec *codec, AVCodecContext *ctx, const QStringList &voulus)
{
    const AVPixelFormat *acceptes = nullptr;
    int n = 0;
    avcodec_get_supported_config(ctx, codec, AV_CODEC_CONFIG_PIX_FORMAT, 0,
                                 reinterpret_cast<const void **>(&acceptes), &n);
    for (const QString &v : voulus) {
        const AVPixelFormat f = av_get_pix_fmt(v.toLatin1().constData());
        if (f == AV_PIX_FMT_NONE)
            continue;
        if (!acceptes)
            return f;
        for (int i = 0; i < n; ++i)
            if (acceptes[i] == f)
                return f;
    }
    return (acceptes && n > 0) ? acceptes[0] : AV_PIX_FMT_NONE;
}

// qualité 0..100 -> réglages de chaque encodeur
void regler(AVCodecContext *c, const QString &enc, int q, AVDictionary **o, double ips)
{
    const double k = std::clamp(q, 0, 100) / 100.0;
    auto mettre = [&](const char *cle, double v) { av_dict_set(o, cle, QByteArray::number(int(std::lround(v))).constData(), 0); };
    auto debit = [&](double bpp) { c->bit_rate = int64_t(c->width * double(c->height) * ips * bpp); };
    if (enc.endsWith("_nvenc")) {
        av_dict_set(o, "rc", "vbr", 0);
        mettre("cq", 38 - k * 22);
        av_dict_set(o, "preset", "p5", 0);
        c->bit_rate = 0;
    } else if (enc.endsWith("_amf")) {
        av_dict_set(o, "rc", "cqp", 0);
        for (const char *x : {"qp_i", "qp_p", "qp_b"})
            mettre(x, 40 - k * 24);
        av_dict_set(o, "quality", "quality", 0);
    } else if (enc.endsWith("_qsv")) {
        c->global_quality = int(std::lround(40 - k * 22));
    } else if (enc.endsWith("_mf")) {
        av_dict_set(o, "rate_control", "quality", 0);
        mettre("quality", 30 + k * 70);
        debit(0.05 + k * 0.25);
    } else if (enc == "libopenh264") {
        debit(0.05 + k * 0.25);
    } else if (enc == "libsvtav1") {
        mettre("crf", 50 - k * 30);
        av_dict_set(o, "preset", "8", 0);
    } else if (enc == "libvpx-vp9") {
        mettre("crf", 45 - k * 30);
        c->bit_rate = 0;
        av_dict_set(o, "deadline", "good", 0);
        av_dict_set(o, "cpu-used", "4", 0);
        av_dict_set(o, "row-mt", "1", 0);
    } else if (enc == "libvpx") {
        mettre("crf", std::clamp(40 - k * 30, 4.0, 63.0));
        debit(0.4);
        av_dict_set(o, "deadline", "good", 0);
        av_dict_set(o, "cpu-used", "2", 0);
    } else if (enc == "mpeg2video" || enc == "mpeg4" || enc == "wmv2" || enc == "mjpeg") {
        c->flags |= AV_CODEC_FLAG_QSCALE;
        c->global_quality = int(FF_QP2LAMBDA * (2 + (1 - k) * 18));
        if (enc == "mpeg2video") {
            c->max_b_frames = 2;
            c->rc_max_rate = 9'000'000;
            c->rc_buffer_size = 1'835'008;
        }
    } else if (enc == "libwebp_anim" || enc == "libwebp") {
        mettre("quality", k * 100);
    }
}

// sRGB -> linéaire (pour OpenEXR)
float lineaire(float v)
{
    return v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
}

struct Sortie {
    AVFormatContext *fc = nullptr;
    AVCodecContext *cc = nullptr;
    AVStream *st = nullptr;
    SwsContext *sws = nullptr;
    AVFrame *frame = nullptr;
    AVPacket *pkt = nullptr;
    AVFilterGraph *graphe = nullptr;
    AVFilterContext *source = nullptr, *sourcePalette = nullptr, *puits = nullptr;
    bool entete = false;

    ~Sortie()
    {
        if (graphe)
            avfilter_graph_free(&graphe);
        if (sws)
            sws_freeContext(sws);
        av_frame_free(&frame);
        av_packet_free(&pkt);
        avcodec_free_context(&cc);
        if (fc) {
            if (!(fc->oformat->flags & AVFMT_NOFILE) && fc->pb)
                avio_closep(&fc->pb);
            avformat_free_context(fc);
        }
    }
};

int ecrirePaquets(Sortie &s)
{
    for (;;) {
        int e = avcodec_receive_packet(s.cc, s.pkt);
        if (e == AVERROR(EAGAIN) || e == AVERROR_EOF)
            return 0;
        if (e < 0)
            return e;
        av_packet_rescale_ts(s.pkt, s.cc->time_base, s.st->time_base);
        s.pkt->stream_index = s.st->index;
        e = av_interleaved_write_frame(s.fc, s.pkt);
        if (e < 0)
            return e;
    }
}

// GIF : palette calculée sur toutes les images (1er passage), puis appliquée avec un tramage doux
AVFrame *paletteGif(const QVector<QImage> &images, bool alpha, AVRational tb, QString *erreur)
{
    if (images.isEmpty())
        return nullptr;
    AVFilterGraph *g = avfilter_graph_alloc();
    AVFilterContext *src = nullptr, *pg = nullptr, *sink = nullptr;
    const QByteArray args = QStringLiteral("video_size=%1x%2:pix_fmt=%3:time_base=%4/%5:pixel_aspect=1/1")
                                .arg(images[0].width()).arg(images[0].height()).arg(int(AV_PIX_FMT_BGRA))
                                .arg(tb.num).arg(tb.den).toLatin1();
    const QByteArray opt = alpha ? "stats_mode=full:reserve_transparent=1" : "stats_mode=full:reserve_transparent=0";
    int e = avfilter_graph_create_filter(&src, avfilter_get_by_name("buffer"), "in", args.constData(), nullptr, g);
    if (e >= 0)
        e = avfilter_graph_create_filter(&pg, avfilter_get_by_name("palettegen"), "pg", opt.constData(), nullptr, g);
    if (e >= 0)
        e = avfilter_graph_create_filter(&sink, avfilter_get_by_name("buffersink"), "out", nullptr, nullptr, g);
    if (e >= 0)
        e = avfilter_link(src, 0, pg, 0);
    if (e >= 0)
        e = avfilter_link(pg, 0, sink, 0);
    if (e >= 0)
        e = avfilter_graph_config(g, nullptr);
    AVFrame *pal = nullptr;
    if (e >= 0) {
        for (int i = 0; i < images.size() && e >= 0; ++i) {
            AVFrame *f = av_frame_alloc();
            f->format = AV_PIX_FMT_BGRA;
            f->width = images[i].width();
            f->height = images[i].height();
            f->pts = i;
            av_frame_get_buffer(f, 0);
            for (int y = 0; y < f->height; ++y)
                memcpy(f->data[0] + y * f->linesize[0], images[i].constScanLine(y), size_t(f->width) * 4);
            e = av_buffersrc_add_frame(src, f);
            av_frame_free(&f);
        }
        av_buffersrc_add_frame(src, nullptr);
        pal = av_frame_alloc();
        if (av_buffersink_get_frame(sink, pal) < 0)
            av_frame_free(&pal);
    }
    if (!pal && erreur)
        *erreur = tr("Calcul de la palette du GIF impossible.") + (e < 0 ? QStringLiteral(" (") + erreurAv(e) + ')' : QString());
    avfilter_graph_free(&g);
    return pal;
}

} // namespace

ResultatExport exporter(const Projet &p, const ReglagesExport &r, const SuiviExport &suivi)
{
    ResultatExport res;
    if (qEnvironmentVariableIsEmpty("SVT_LOG"))
        qputenv("SVT_LOG", "1");                   // SVT-AV1 : seulement les erreurs
    av_log_set_level(AV_LOG_ERROR);
    const FormatExport *f = formatExport(r.format);
    const Composition *c0 = p.composition(r.composition.isEmpty() ? p.active : r.composition);
    if (!f || !c0) {
        res.erreur = tr("Format ou composition inconnus.");
        return res;
    }
    Composition comp = *c0;
    const bool alpha = r.alpha && !f->formatsAlpha.isEmpty();
    if (alpha)
        comp.fond = Qt::transparent;
    const double echelle = std::clamp(r.echelle, 0.05, 4.0);
    int w = std::max(2, int(std::lround(comp.largeur * echelle)));
    int h = std::max(2, int(std::lround(comp.hauteur * echelle)));
    if (f->pair) {
        w &= ~1;
        h &= ~1;
    }
    const AVRational fr = cadence(comp.ips);
    const AVRational tb = av_inv_q(fr);
    const int total = nombreImages(comp, r);
    const qint64 premiere = qint64(std::floor(r.debut * comp.ips + 0.5));
    Rendu rendu;

    // nom du fichier (suite d'images : motif nom_%05d.ext)
    QString fichier = r.fichier;
    QDir().mkpath(QFileInfo(fichier).absolutePath());
    if (f->genre == GenreExport::Images) {
        QString base = QFileInfo(fichier).completeBaseName();
        base.remove(QRegularExpression(QStringLiteral("\\d+$")));
        fichier = QFileInfo(fichier).absoluteDir().filePath(base + QStringLiteral("%05d.") + f->extension);
    }
    const QByteArray chemin = QDir::toNativeSeparators(fichier).toUtf8();

    // image n de l'exportation, à la taille de sortie, ARGB non prémultiplié (BGRA en mémoire)
    auto image = [&](int n) {
        const double t = (premiere + n) / comp.ips;
        QImage img = rendu.image(p, comp, t, 1.0);
        if (img.width() != w || img.height() != h)
            img = img.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        if (!alpha) {                               // sans transparence : posé sur du noir
            QImage plein(img.size(), QImage::Format_ARGB32_Premultiplied);
            plein.fill(Qt::black);
            QPainter pt(&plein);
            pt.drawImage(0, 0, img);
            pt.end();
            img = plein;
        }
        return img.convertToFormat(QImage::Format_ARGB32);
    };

    auto s = std::make_unique<Sortie>();
    const QByteArray mux = f->conteneur.toLatin1();
    int e = avformat_alloc_output_context2(&s->fc, nullptr, mux.isEmpty() ? nullptr : mux.constData(), chemin.constData());
    if (e < 0 || !s->fc) {
        res.erreur = tr("Format de fichier non disponible : %1").arg(erreurAv(e));
        return res;
    }

    // encodeur : le premier qui s'ouvre (carte graphique absente ou occupée : le suivant)
    QStringList essais;
    for (const QString &nomEnc : f->encodeurs) {
        const AVCodec *codec = avcodec_find_encoder_by_name(nomEnc.toLatin1().constData());
        if (!codec)
            continue;
        AVCodecContext *cc = avcodec_alloc_context3(codec);
        cc->width = w;
        cc->height = h;
        cc->time_base = tb;
        cc->framerate = fr;
        cc->sample_aspect_ratio = {1, 1};
        cc->gop_size = std::max(1, int(std::lround(comp.ips * 2)));
        cc->pix_fmt = choisirPixels(codec, cc, alpha ? f->formatsAlpha : f->formatsPixels);
        if (const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(cc->pix_fmt); d && !(d->flags & AV_PIX_FMT_FLAG_RGB) &&
                                                                          cc->pix_fmt != AV_PIX_FMT_PAL8)
            cc->color_range = QByteArray(d->name).startsWith("yuvj") ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
        cc->colorspace = AVCOL_SPC_BT709;
        cc->color_primaries = AVCOL_PRI_BT709;
        cc->color_trc = AVCOL_TRC_BT709;
        if (cc->pix_fmt == AV_PIX_FMT_NONE) {
            avcodec_free_context(&cc);
            continue;
        }
        if (s->fc->oformat->flags & AVFMT_GLOBALHEADER)
            cc->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
        AVDictionary *opts = nullptr;
        QByteArray etiquette;
        for (const auto &[cle, val] : f->options) {
            if (cle == "tag")
                etiquette = val.toLatin1();
            else
                av_dict_set(&opts, cle.toLatin1().constData(), val.toLatin1().constData(), 0);
        }
        if (f->qualite)
            regler(cc, nomEnc, r.qualite, &opts, comp.ips);
        if (nomEnc.startsWith("libvpx") && alpha)
            av_dict_set(&opts, "auto-alt-ref", "0", 0);
        if (etiquette.size() == 4)
            cc->codec_tag = MKTAG(etiquette[0], etiquette[1], etiquette[2], etiquette[3]);
        e = avcodec_open2(cc, codec, &opts);
        av_dict_free(&opts);
        if (e >= 0) {
            s->cc = cc;
            res.encodeur = nomEnc;
            break;
        }
        essais << QStringLiteral("%1 : %2").arg(nomEnc, erreurAv(e));
        avcodec_free_context(&cc);
    }
    if (!s->cc) {
        res.erreur = tr("Aucun encodeur n'a pu démarrer pour ce format.") +
                     (essais.isEmpty() ? QString() : QStringLiteral("\n") + essais.join('\n'));
        return res;
    }
    s->st = avformat_new_stream(s->fc, nullptr);
    s->st->time_base = s->cc->time_base;
    s->st->avg_frame_rate = fr;
    avcodec_parameters_from_context(s->st->codecpar, s->cc);
    if (!(s->fc->oformat->flags & AVFMT_NOFILE)) {
        e = avio_open(&s->fc->pb, chemin.constData(), AVIO_FLAG_WRITE);
        if (e < 0) {
            res.erreur = tr("Impossible d'écrire le fichier : %1").arg(erreurAv(e));
            return res;
        }
    }
    AVDictionary *mopts = nullptr;
    if (f->genre == GenreExport::Images)
        av_dict_set(&mopts, "start_number", "0", 0);
    if (f->id == "gif")
        av_dict_set(&mopts, "loop", "0", 0);
    if (f->conteneur == "mp4" || f->conteneur == "mov")
        av_dict_set(&mopts, "movflags", "+faststart", 0);
    e = avformat_write_header(s->fc, &mopts);
    av_dict_free(&mopts);
    if (e < 0) {
        res.erreur = tr("Impossible de commencer le fichier : %1").arg(erreurAv(e));
        return res;
    }
    s->entete = true;
    s->pkt = av_packet_alloc();
    s->frame = av_frame_alloc();
    s->frame->format = s->cc->pix_fmt;
    s->frame->width = w;
    s->frame->height = h;
    s->frame->color_range = s->cc->color_range;
    av_frame_get_buffer(s->frame, 0);

    const bool gif = s->cc->pix_fmt == AV_PIX_FMT_PAL8;
    const bool flottant = s->cc->pix_fmt == AV_PIX_FMT_GBRPF32LE || s->cc->pix_fmt == AV_PIX_FMT_GBRAPF32LE;
    bool annule = false;

    auto encoder = [&](AVFrame *fr2) -> bool {
        int x = avcodec_send_frame(s->cc, fr2);
        if (x < 0 && x != AVERROR_EOF) {
            res.erreur = tr("Erreur d'encodage : %1").arg(erreurAv(x));
            return false;
        }
        x = ecrirePaquets(*s);
        if (x < 0) {
            res.erreur = tr("Erreur d'écriture : %1").arg(erreurAv(x));
            return false;
        }
        return true;
    };

    if (gif) {
        // 1er passage : toutes les images (pour la palette) ; GIF : animations courtes, gardées en mémoire
        QVector<QImage> images;
        images.reserve(total);
        for (int n = 0; n < total; ++n) {
            images.append(image(n));
            if (suivi && !suivi(n / 2, total)) {
                annule = true;
                break;
            }
        }
        AVFrame *pal = annule ? nullptr : paletteGif(images, alpha, tb, &res.erreur);
        if (pal) {
            s->graphe = avfilter_graph_alloc();
            const QByteArray a1 = QStringLiteral("video_size=%1x%2:pix_fmt=%3:time_base=%4/%5:pixel_aspect=1/1")
                                      .arg(w).arg(h).arg(int(AV_PIX_FMT_BGRA)).arg(tb.num).arg(tb.den).toLatin1();
            const QByteArray a2 = QStringLiteral("video_size=%1x%2:pix_fmt=%3:time_base=%4/%5:pixel_aspect=1/1")
                                      .arg(pal->width).arg(pal->height).arg(pal->format).arg(tb.num).arg(tb.den).toLatin1();
            AVFilterContext *pu = nullptr;
            int x = avfilter_graph_create_filter(&s->source, avfilter_get_by_name("buffer"), "in", a1.constData(), nullptr, s->graphe);
            if (x >= 0)
                x = avfilter_graph_create_filter(&s->sourcePalette, avfilter_get_by_name("buffer"), "pal", a2.constData(), nullptr, s->graphe);
            if (x >= 0)
                x = avfilter_graph_create_filter(&pu, avfilter_get_by_name("paletteuse"), "pu",
                                                 "dither=sierra2_4a:alpha_threshold=128", nullptr, s->graphe);
            if (x >= 0)
                x = avfilter_graph_create_filter(&s->puits, avfilter_get_by_name("buffersink"), "out", nullptr, nullptr, s->graphe);
            if (x >= 0) x = avfilter_link(s->source, 0, pu, 0);
            if (x >= 0) x = avfilter_link(s->sourcePalette, 0, pu, 1);
            if (x >= 0) x = avfilter_link(pu, 0, s->puits, 0);
            if (x >= 0) x = avfilter_graph_config(s->graphe, nullptr);
            if (x >= 0) {
                pal->pts = 0;
                av_buffersrc_add_frame(s->sourcePalette, pal);
                av_buffersrc_add_frame(s->sourcePalette, nullptr);
            }
            av_frame_free(&pal);
            if (x < 0)
                res.erreur = tr("Préparation du GIF impossible : %1").arg(erreurAv(x));
            AVFrame *sortie = av_frame_alloc();
            auto vider = [&]() -> bool {
                while (av_buffersink_get_frame(s->puits, sortie) >= 0) {
                    sortie->pict_type = AV_PICTURE_TYPE_NONE;
                    const bool ok = encoder(sortie);
                    av_frame_unref(sortie);
                    if (!ok)
                        return false;
                }
                return true;
            };
            for (int n = 0; x >= 0 && res.erreur.isEmpty() && n < images.size(); ++n) {
                AVFrame *fi = av_frame_alloc();
                fi->format = AV_PIX_FMT_BGRA;
                fi->width = w;
                fi->height = h;
                fi->pts = n;
                av_frame_get_buffer(fi, 0);
                for (int y = 0; y < h; ++y)
                    memcpy(fi->data[0] + y * fi->linesize[0], images[n].constScanLine(y), size_t(w) * 4);
                av_buffersrc_add_frame(s->source, fi);
                av_frame_free(&fi);
                images[n] = QImage();
                if (!vider())
                    break;
                ++res.images;
                if (suivi && !suivi(total / 2 + n / 2, total)) {
                    annule = true;
                    break;
                }
            }
            if (!annule && res.erreur.isEmpty()) {
                av_buffersrc_add_frame(s->source, nullptr);
                vider();
            }
            av_frame_free(&sortie);
        }
    } else {
        if (!flottant)
            s->sws = sws_getContext(w, h, AV_PIX_FMT_BGRA, w, h, s->cc->pix_fmt,
                                    SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT, nullptr, nullptr, nullptr);
        if (!flottant && !s->sws) {
            res.erreur = tr("Conversion des couleurs impossible vers %1.").arg(av_get_pix_fmt_name(s->cc->pix_fmt));
            return res;
        }
        if (s->sws) {                               // couleurs BT.709, plage limitée pour la vidéo YUV
            const int *coefs = sws_getCoefficients(SWS_CS_ITU709);
            const int plageSortie = s->cc->color_range == AVCOL_RANGE_JPEG || s->cc->color_range == AVCOL_RANGE_UNSPECIFIED;
            sws_setColorspaceDetails(s->sws, coefs, 1, coefs, plageSortie, 0, 1 << 16, 1 << 16);
        }
        for (int n = 0; n < total; ++n) {
            const QImage img = image(n);
            av_frame_make_writable(s->frame);
            if (flottant) {
                // plans G, B, R (, A), couleurs linéaires
                const bool a = s->cc->pix_fmt == AV_PIX_FMT_GBRAPF32LE;
                for (int y = 0; y < h; ++y) {
                    const QRgb *l = reinterpret_cast<const QRgb *>(img.constScanLine(y));
                    float *g = reinterpret_cast<float *>(s->frame->data[0] + y * s->frame->linesize[0]);
                    float *b = reinterpret_cast<float *>(s->frame->data[1] + y * s->frame->linesize[1]);
                    float *rr = reinterpret_cast<float *>(s->frame->data[2] + y * s->frame->linesize[2]);
                    float *al = a ? reinterpret_cast<float *>(s->frame->data[3] + y * s->frame->linesize[3]) : nullptr;
                    for (int x = 0; x < w; ++x) {
                        const float A = qAlpha(l[x]) / 255.f;
                        // EXR : couleurs prémultipliées par la transparence
                        g[x] = lineaire(qGreen(l[x]) / 255.f) * (a ? A : 1.f);
                        b[x] = lineaire(qBlue(l[x]) / 255.f) * (a ? A : 1.f);
                        rr[x] = lineaire(qRed(l[x]) / 255.f) * (a ? A : 1.f);
                        if (al)
                            al[x] = A;
                    }
                }
            } else {
                const uint8_t *src[1] = {img.constBits()};
                const int pas[1] = {int(img.bytesPerLine())};
                sws_scale(s->sws, src, pas, 0, h, s->frame->data, s->frame->linesize);
            }
            s->frame->pts = n;
            if (!encoder(s->frame))
                break;
            ++res.images;
            if (suivi && !suivi(n + 1, total)) {
                annule = true;
                break;
            }
        }
    }
    if (res.erreur.isEmpty() && !annule) {
        if (encoder(nullptr))                       // vider l'encodeur
            av_write_trailer(s->fc);
    }
    const bool echec = annule || !res.erreur.isEmpty();
    s.reset();                                     // fichier fermé avant de l'effacer
    if (echec) {
        if (f->genre == GenreExport::Images) {
            for (int n = 0; n < total; ++n)
                QFile::remove(QString(fichier).replace(QStringLiteral("%05d"), QStringLiteral("%1").arg(n, 5, 10, QLatin1Char('0'))));
        } else {
            QFile::remove(fichier);
        }
        if (annule && res.erreur.isEmpty())
            res.erreur = tr("Exportation arrêtée.");
        return res;
    }
    res.ok = true;
    return res;
}

} // namespace motion
