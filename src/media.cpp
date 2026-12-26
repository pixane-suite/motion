#include "media.h"
#include "journal_bord.h"

#include <QDir>
#include <QSet>
#include <QTransform>

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/display.h>
#include <libavutil/hwcontext.h>
#include <libavutil/opt.h>
#include <libavutil/pixdesc.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <atomic>
#include <deque>
#include <mutex>
#include <thread>

namespace motion {

namespace {

QByteArray cheminFf(const QString &f)
{
    return QDir::toNativeSeparators(f).toUtf8();
}

// rotation (degrés, sens des aiguilles) demandée par la vidéo (téléphones)
double rotationDe(const AVStream *s)
{
    const AVPacketSideData *d = av_packet_side_data_get(s->codecpar->coded_side_data, s->codecpar->nb_coded_side_data,
                                                        AV_PKT_DATA_DISPLAYMATRIX);
    if (!d || d->size < 9 * 4)
        return 0;
    const double r = -av_display_rotation_get(reinterpret_cast<const int32_t *>(d->data));
    if (std::isnan(r))
        return 0;
    double a = std::fmod(std::round(r / 90.0) * 90.0, 360.0);
    return a < 0 ? a + 360 : a;
}

// VP8 / VP9 avec transparence : seul le décodeur libvpx lit la couche de transparence
const AVCodec *decodeurVideo(const AVStream *s, bool *alpha)
{
    const AVDictionaryEntry *e = av_dict_get(s->metadata, "alpha_mode", nullptr, 0);
    const bool a = e && QByteArray(e->value) == "1";
    const AVCodec *c = nullptr;
    if (a && s->codecpar->codec_id == AV_CODEC_ID_VP9)
        c = avcodec_find_decoder_by_name("libvpx-vp9");
    else if (a && s->codecpar->codec_id == AV_CODEC_ID_VP8)
        c = avcodec_find_decoder_by_name("libvpx");
    if (!c)
        c = avcodec_find_decoder(s->codecpar->codec_id);
    if (alpha) {
        const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(AVPixelFormat(s->codecpar->format));
        *alpha = a || (d && (d->flags & AV_PIX_FMT_FLAG_ALPHA));
    }
    return c;
}

// processeur par défaut : mesuré plus rapide ici (4K : 17 contre 13 à 14 images/s, la recopie et la conversion de
// l'image se font sur un seul fil) ; la carte graphique soulage un processeur faible (Affichage > Décodage…)
std::atomic<bool> g_materiel{false};

// format des images de la carte graphique demandé au décodeur
enum AVPixelFormat choisirFormatMateriel(AVCodecContext *cc, const enum AVPixelFormat *proposes)
{
    const auto voulu = AVPixelFormat(reinterpret_cast<intptr_t>(cc->opaque));
    for (const AVPixelFormat *f = proposes; *f != AV_PIX_FMT_NONE; ++f)
        if (*f == voulu)
            return *f;
    // pas possible pour cette vidéo : le premier format du processeur
    for (const AVPixelFormat *f = proposes; *f != AV_PIX_FMT_NONE; ++f) {
        const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(*f);
        if (d && !(d->flags & AV_PIX_FMT_FLAG_HWACCEL))
            return *f;
    }
    return proposes[0];
}

// une carte graphique ouverte par genre, partagée par toutes les vidéos
AVBufferRef *appareil(AVHWDeviceType genre)
{
    static QMutex verrou;
    static QHash<int, AVBufferRef *> ouverts;
    static QSet<int> impossibles;
    QMutexLocker v(&verrou);
    if (impossibles.contains(int(genre)))
        return nullptr;
    if (AVBufferRef *a = ouverts.value(int(genre)))
        return av_buffer_ref(a);
    AVBufferRef *a = nullptr;
    if (av_hwdevice_ctx_create(&a, genre, nullptr, nullptr, 0) < 0 || !a) {
        impossibles.insert(int(genre));
        return nullptr;
    }
    ouverts.insert(int(genre), a);
    return av_buffer_ref(a);
}

} // namespace

void Videos::utiliserMateriel(bool oui)
{
    g_materiel = oui;
}

bool Videos::materiel()
{
    return g_materiel;
}

InfoMedia lireInfos(const QString &fichier)
{
    InfoMedia i;
    AVFormatContext *fc = nullptr;
    if (avformat_open_input(&fc, cheminFf(fichier).constData(), nullptr, nullptr) < 0)
        return i;
    if (avformat_find_stream_info(fc, nullptr) < 0) {
        avformat_close_input(&fc);
        return i;
    }
    const int sv = av_find_best_stream(fc, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    const int sa = av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (fc->duration > 0)
        i.duree = fc->duration / double(AV_TIME_BASE);
    if (sv >= 0 && !(fc->streams[sv]->disposition & AV_DISPOSITION_ATTACHED_PIC)) {
        const AVStream *s = fc->streams[sv];
        i.video = true;
        i.largeur = s->codecpar->width;
        i.hauteur = s->codecpar->height;
        const double r = rotationDe(s);
        if (r == 90 || r == 270)
            std::swap(i.largeur, i.hauteur);
        const AVRational f = s->avg_frame_rate.num ? s->avg_frame_rate : s->r_frame_rate;
        i.ips = f.num && f.den ? av_q2d(f) : 0;
        if (s->duration > 0 && s->time_base.den)
            i.duree = std::max(i.duree, s->duration * av_q2d(s->time_base));
        decodeurVideo(s, &i.alpha);
        const QByteArray nom = fc->iformat->name;
        i.fixe = i.duree <= 0 || nom.contains("_pipe") || nom == "image2" || s->nb_frames == 1;
    }
    i.audio = sa >= 0;
    i.ok = i.video || i.audio;
    avformat_close_input(&fc);
    return i;
}

// ================================================================== vidéo
// Image brute d'une vidéo -> image à dessiner (BGRA). Un convertisseur par fil.
class Convertisseur
{
public:
    explicit Convertisseur(int fils = 0) : m_fils(fils) {}   // 0 : tous les cœurs
    Convertisseur(const Convertisseur &) = delete;
    Convertisseur &operator=(const Convertisseur &) = delete;
    ~Convertisseur()
    {
        if (m_sws)
            sws_freeContext(m_sws);
        sws_free_context(&m_swsFils);
        av_frame_free(&m_sortie);
    }

    QImage convertir(AVFrame *m_frame, double rotation)
    {
        const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(AVPixelFormat(m_frame->format));
        const bool alpha = d && (d->flags & AV_PIX_FMT_FLAG_ALPHA);
        m_sws = sws_getCachedContext(m_sws, m_frame->width, m_frame->height, AVPixelFormat(m_frame->format),
                                     m_frame->width, m_frame->height, AV_PIX_FMT_BGRA,
                                     SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT, nullptr, nullptr, nullptr);
        if (!m_sws)
            return {};
        // couleurs : BT.709 pour la HD, BT.601 pour les petites vidéos ; plage d'après la vidéo
        int espace = m_frame->colorspace == AVCOL_SPC_BT470BG || m_frame->colorspace == AVCOL_SPC_SMPTE170M ? SWS_CS_ITU601
                     : m_frame->colorspace == AVCOL_SPC_BT709 ? SWS_CS_ITU709
                     : m_frame->height >= 720 ? SWS_CS_ITU709 : SWS_CS_ITU601;
        const int plein = m_frame->color_range == AVCOL_RANGE_JPEG || (d && (d->flags & AV_PIX_FMT_FLAG_RGB)) ||
                          QByteArray(d ? d->name : "").startsWith("yuvj");
        sws_setColorspaceDetails(m_sws, sws_getCoefficients(espace), plein, sws_getCoefficients(SWS_CS_ITU709), 1, 0,
                                 1 << 16, 1 << 16);
        QImage img(m_frame->width, m_frame->height, alpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
        if (!convertirEnFils(m_frame, img, espace, plein)) {
            uint8_t *dst[4] = {img.bits(), nullptr, nullptr, nullptr};
            int pas[4] = {int(img.bytesPerLine()), 0, 0, 0};
            sws_scale(m_sws, m_frame->data, m_frame->linesize, 0, m_frame->height, dst, pas);
        }
        if (alpha)
            img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (rotation != 0)
            img = img.transformed(QTransform().rotate(rotation));
        return img;
    }

private:
    // Conversion sur tous les cœurs (nouvelle interface de swscale) : 4K en BGRA environ 3 fois plus vite qu'avec un
    // seul fil. Mêmes réglages de couleur que l'ancienne (espace YUV, plage, sans changer les primaires ni la courbe).
    // Faux si elle échoue : l'ancienne conversion prend le relais. PIXANE_SWS_ANCIEN=1 : l'ancienne (essais).
    bool convertirEnFils(AVFrame *src, QImage &img, int espace, bool plein)
    {
        if (m_swsEchec || qEnvironmentVariableIsSet("PIXANE_SWS_ANCIEN"))
            return false;
        if (!m_swsFils) {
            m_swsFils = sws_alloc_context();
            m_sortie = av_frame_alloc();
            if (!m_swsFils || !m_sortie) {
                m_swsEchec = true;
                return false;
            }
            m_swsFils->threads = m_fils;
            m_swsFils->flags = SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT;
        }
        const AVColorSpace cs = src->colorspace;
        const AVColorRange cr = src->color_range;
        const AVPixFmtDescriptor *d = av_pix_fmt_desc_get(AVPixelFormat(src->format));
        if (!(d && (d->flags & AV_PIX_FMT_FLAG_RGB))) {
            src->colorspace = espace == SWS_CS_ITU601 ? AVCOL_SPC_SMPTE170M : AVCOL_SPC_BT709;
            src->color_range = plein ? AVCOL_RANGE_JPEG : AVCOL_RANGE_MPEG;
        }
        av_frame_unref(m_sortie);
        m_sortie->format = AV_PIX_FMT_BGRA;
        m_sortie->width = src->width;
        m_sortie->height = src->height;
        m_sortie->data[0] = img.bits();
        m_sortie->linesize[0] = int(img.bytesPerLine());
        m_sortie->colorspace = AVCOL_SPC_RGB;
        m_sortie->color_range = AVCOL_RANGE_JPEG;
        m_sortie->color_primaries = src->color_primaries;
        m_sortie->color_trc = src->color_trc;
        m_sortie->chroma_location = src->chroma_location;
        const int ok = sws_scale_frame(m_swsFils, m_sortie, src);
        src->colorspace = cs;
        src->color_range = cr;
        m_sortie->data[0] = nullptr;
        if (ok < 0) {
            m_swsEchec = true;
            return false;
        }
        return true;
    }

    const int m_fils;
    SwsContext *m_sws = nullptr, *m_swsFils = nullptr;
    AVFrame *m_sortie = nullptr;
    bool m_swsEchec = false;
};

class LecteurVideo
{
public:
    explicit LecteurVideo(const QString &fichier)
    {
        if (avformat_open_input(&m_fc, cheminFf(fichier).constData(), nullptr, nullptr) < 0)
            return;
        avformat_find_stream_info(m_fc, nullptr);
        m_flux = av_find_best_stream(m_fc, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
        if (m_flux < 0)
            return;
        AVStream *s = m_fc->streams[m_flux];
        for (unsigned i = 0; i < m_fc->nb_streams; ++i)
            if (int(i) != m_flux)
                m_fc->streams[i]->discard = AVDISCARD_ALL;
        const AVCodec *codec = decodeurVideo(s, nullptr);
        if (!codec)
            return;
        bool alpha = false;
        decodeurVideo(s, &alpha);
        // carte graphique d'abord (sauf transparence : elle ne la décode pas), sinon le processeur
        if (g_materiel && !alpha && qEnvironmentVariableIsEmpty("PIXANE_SANS_MATERIEL")) {
            // essais : PIXANE_MATERIEL=cuda essaie CUDA d'abord
            const bool cudaDabord = qEnvironmentVariable("PIXANE_MATERIEL") == QLatin1String("cuda");
            for (AVHWDeviceType genre : cudaDabord ? std::initializer_list<AVHWDeviceType>{AV_HWDEVICE_TYPE_CUDA, AV_HWDEVICE_TYPE_D3D11VA}
                                                   : std::initializer_list<AVHWDeviceType>{AV_HWDEVICE_TYPE_D3D11VA, AV_HWDEVICE_TYPE_CUDA}) {
                AVPixelFormat format = AV_PIX_FMT_NONE;
                for (int i = 0;; ++i) {
                    const AVCodecHWConfig *h = avcodec_get_hw_config(codec, i);
                    if (!h)
                        break;
                    if ((h->methods & AV_CODEC_HW_CONFIG_METHOD_HW_DEVICE_CTX) && h->device_type == genre) {
                        format = h->pix_fmt;
                        break;
                    }
                }
                if (format == AV_PIX_FMT_NONE)
                    continue;
                AVBufferRef *a = appareil(genre);
                if (!a)
                    continue;
                m_cc = avcodec_alloc_context3(codec);
                avcodec_parameters_to_context(m_cc, s->codecpar);
                m_cc->hw_device_ctx = a;
                m_cc->opaque = reinterpret_cast<void *>(intptr_t(format));
                m_cc->get_format = choisirFormatMateriel;
                m_cc->extra_hw_frames = 4;   // images gardées (avant / suivante) en plus de celles du décodeur
                if (avcodec_open2(m_cc, codec, nullptr) >= 0) {
                    m_formatMateriel = format;
                    m_decodage = QString::fromLatin1(av_hwdevice_get_type_name(genre));
                    break;
                }
                avcodec_free_context(&m_cc);
            }
        }
        if (!m_cc) {
            m_cc = avcodec_alloc_context3(codec);
            avcodec_parameters_to_context(m_cc, s->codecpar);
            m_cc->thread_count = 0;
            if (avcodec_open2(m_cc, codec, nullptr) < 0) {
                avcodec_free_context(&m_cc);
                return;
            }
            m_decodage = QStringLiteral("processeur");
        }
        m_tb = av_q2d(s->time_base);
        m_debut = s->start_time != AV_NOPTS_VALUE ? s->start_time * m_tb : 0;
        const AVRational f = s->avg_frame_rate.num ? s->avg_frame_rate : s->r_frame_rate;
        m_pas = f.num && f.den ? 1.0 / av_q2d(f) : 1.0 / 25;
        m_duree = m_fc->duration > 0 ? m_fc->duration / double(AV_TIME_BASE) : 0;
        if (s->duration > 0)
            m_duree = std::max(m_duree, s->duration * m_tb);
        m_rotation = rotationDe(s);
        m_pkt = av_packet_alloc();
        m_frame = av_frame_alloc();
        m_copie = av_frame_alloc();
        m_avant = av_frame_alloc();
        m_garde = av_frame_alloc();
    }

    QString decodage() const { return m_decodage; }

    // --- images brutes, dans l'ordre (VideosPartagees) ---
    bool ouvert() const { return m_cc != nullptr; }
    bool dehors(double t) const { return t < 0 || (m_duree > 0 && t >= m_duree + m_pas * 0.5); }
    double rotation() const { return m_rotation; }
    void allerA(double t) { chercher(t); }
    // image suivante, toujours en mémoire centrale ; nulle à la fin du fichier
    AVFrame *suivante(double *t)
    {
        while (lireImage(t)) {
            AVFrame *f = av_frame_alloc();
            if (m_formatMateriel != AV_PIX_FMT_NONE && m_frame->format == m_formatMateriel) {
                if (av_hwframe_transfer_data(f, m_frame, 0) < 0) {
                    av_frame_free(&f);
                    continue;
                }
                av_frame_copy_props(f, m_frame);
                av_frame_unref(m_frame);
            } else {
                av_frame_move_ref(f, m_frame);
            }
            return f;
        }
        return nullptr;
    }

    ~LecteurVideo()
    {
        av_frame_free(&m_frame);
        av_frame_free(&m_copie);
        av_frame_free(&m_avant);
        av_frame_free(&m_garde);
        av_packet_free(&m_pkt);
        avcodec_free_context(&m_cc);
        avformat_close_input(&m_fc);
    }

    QImage image(double t)
    {
        if (!m_cc)
            return {};
        if (t < 0 || (m_duree > 0 && t >= m_duree + m_pas * 0.5))
            return {};
        // image déjà là ?
        if (!m_image.isNull() && t >= m_tImage - 1e-6 && t < m_tImage + m_pas - 1e-6)
            return m_image;
        // en avant, pas trop loin : on continue à décoder ; sinon on saute
        if (m_image.isNull() || t < m_tImage || t > m_tImage + 3.0)
            chercher(t);
        // Les images décodées en chemin restent brutes (simple référence) : seule celle qui est rendue est convertie
        // (convertir chaque image sautée coûtait plus que le décodage, 344 ms par image en 4K en sautant 10 images).
        QImage avantImage;                         // image déjà convertie, d'avant t
        bool avantBrute = false;                   // m_avant : image brute d'avant t
        double tAvant = -1;
        if (!m_image.isNull() && m_tImage <= t) {
            avantImage = m_image;
            tAvant = m_tImage;
        }
        auto rendreAvant = [&] {
            if (avantBrute) {
                m_image = imageDe(m_avant);
                m_tImage = tAvant;
            } else if (!avantImage.isNull()) {
                m_image = avantImage;
                m_tImage = tAvant;
            }
            return avantBrute || !avantImage.isNull() ? m_image : QImage();
        };
        for (int garde = 0; garde < 2000; ++garde) {
            double tf;
            if (!lireImage(&tf))                   // fin du fichier : dernière image
                return rendreAvant();
            if (tf > t + 1e-4) {                   // dépassé : l'image d'avant est la bonne
                if (!avantBrute && avantImage.isNull()) {   // rien avant (début du fichier) : celle-ci
                    m_image = imageDe(m_frame);
                    m_tImage = std::min(tf, t);
                    return m_image;
                }
                av_frame_unref(m_garde);           // gardée pour le tour suivant
                av_frame_move_ref(m_garde, m_frame);
                m_aGarde = true;
                m_tGarde = tf;
                return rendreAvant();
            }
            av_frame_unref(m_avant);
            av_frame_move_ref(m_avant, m_frame);
            avantBrute = true;
            avantImage = QImage();
            tAvant = tf;
            if (t < tf + m_pas - 1e-6) {           // celle-ci couvre t
                m_image = imageDe(m_avant);
                m_tImage = tAvant;
                return m_image;
            }
        }
        return rendreAvant();
    }

private:
    void chercher(double t)
    {
        const int64_t cible = int64_t((t + m_debut) / m_tb);
        av_seek_frame(m_fc, m_flux, cible, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(m_cc);
        m_image = QImage();
        av_frame_unref(m_garde);
        m_aGarde = false;
        m_fini = false;
    }

    // décode l'image suivante dans m_frame ; *t = son temps dans la source
    bool lireImage(double *t)
    {
        if (m_aGarde) {                            // gardée au tour d'avant
            av_frame_unref(m_frame);
            av_frame_move_ref(m_frame, m_garde);
            m_aGarde = false;
            *t = m_tGarde;
            return true;
        }
        for (;;) {
            const int r = avcodec_receive_frame(m_cc, m_frame);
            if (r >= 0) {
                const int64_t pts = m_frame->best_effort_timestamp != AV_NOPTS_VALUE ? m_frame->best_effort_timestamp : m_frame->pts;
                *t = pts != AV_NOPTS_VALUE ? pts * m_tb - m_debut : 0;
                return true;
            }
            if (r == AVERROR_EOF || m_fini)
                return false;
            const int l = av_read_frame(m_fc, m_pkt);
            if (l < 0) {
                avcodec_send_packet(m_cc, nullptr);
                m_fini = true;
                continue;
            }
            if (m_pkt->stream_index == m_flux)
                avcodec_send_packet(m_cc, m_pkt);
            av_packet_unref(m_pkt);
        }
    }

    QImage imageDe(AVFrame *f)
    {
        if (m_formatMateriel != AV_PIX_FMT_NONE && f->format == m_formatMateriel) {
            // image dans la carte graphique : recopiée en mémoire (NV12 / P010), réglages de couleur compris
            av_frame_unref(m_copie);
            if (av_hwframe_transfer_data(m_copie, f, 0) < 0)
                return {};
            av_frame_copy_props(m_copie, f);
            return m_conv.convertir(m_copie, m_rotation);
        }
        return m_conv.convertir(f, m_rotation);
    }

    Convertisseur m_conv;
    AVFormatContext *m_fc = nullptr;
    AVCodecContext *m_cc = nullptr;
    AVPacket *m_pkt = nullptr;
    AVFrame *m_frame = nullptr;
    AVFrame *m_copie = nullptr;
    AVPixelFormat m_formatMateriel = AV_PIX_FMT_NONE;
    QString m_decodage;
    int m_flux = -1;
    double m_tb = 0, m_debut = 0, m_pas = 1.0 / 25, m_duree = 0, m_rotation = 0;
    bool m_fini = false;
    QImage m_image;
    double m_tImage = 0, m_tGarde = 0;
    AVFrame *m_avant = nullptr, *m_garde = nullptr;   // images brutes : d'avant t, et la suivante gardée
    bool m_aGarde = false;
};

Videos::Videos() = default;
Videos::~Videos() = default;

QImage Videos::image(const QString &fichier, double temps)
{
    std::shared_ptr<LecteurVideo> l;
    {
        QMutexLocker v(&m_verrou);
        auto &x = m_lecteurs[fichier];
        if (!x)
            x = std::make_shared<LecteurVideo>(fichier);
        l = x;
    }
    static QMutex verrouDecodage;   // un décodage à la fois par lecteur
    QMutexLocker v(&verrouDecodage);
    return l->image(temps);
}

QString Videos::decodage(const QString &fichier)
{
    QMutexLocker v(&m_verrou);
    const auto l = m_lecteurs.value(fichier);
    return l ? l->decodage() : QString();
}

void Videos::oublier()
{
    QMutexLocker v(&m_verrou);
    m_lecteurs.clear();
}

// ================================================================== vidéos lues par plusieurs fils à la fois
// Un lecteur avance dans le fichier et garde ses dernières images brutes : les fils qui calculent des images voisines y
// prennent la leur, et la convertissent chacun de leur côté. Le fichier n'est décodé qu'une fois.
struct VideosPartagees::Suite {
    struct Brute {
        double t;
        std::shared_ptr<AVFrame> image;
    };
    Suite(const QString &fichier, int images) : lecteur(fichier), minimum(images) {}

    // image montrée à t : la dernière qui commence avant (la première du fichier s'il n'y en a pas)
    std::shared_ptr<AVFrame> prendre(double t)
    {
        if (!lecteur.ouvert() || lecteur.dehors(t))
            return {};
        if (gardees.empty() || t + 1e-4 < gardees.front().t || t > gardees.back().t + 3.0) {
            const bool avant = !gardees.empty() && t + 1e-4 < gardees.front().t;
            if (!(debut && avant)) {               // (avant la première image du fichier : c'est elle)
                if (avant && gardees.front().t - t < 2)   // image à peine partie : en garder plus (vidéo accélérée…)
                    minimum = std::min(minimum * 2, 600);
                gardees.clear();
                octets = 0;
                fini = debut = false;
                lecteur.allerA(t);
            }
        }
        while (!fini && (gardees.empty() || gardees.back().t <= t + 1e-4)) {
            double tf = 0;
            AVFrame *f = lecteur.suivante(&tf);
            if (!f) {
                fini = true;
                break;
            }
            gardees.push_back({tf, std::shared_ptr<AVFrame>(f, [](AVFrame *x) { av_frame_free(&x); })});
            octets += taille(f);
            if (gardees.size() == 1 && tf > t + 1e-4)
                debut = true;
            // la plus ancienne s'en va quand il y en a assez (jamais les deux dernières : l'image de t et la suivante)
            while (gardees.size() > 2 && ((int(gardees.size()) > minimum && octets > (size_t(128) << 20)) || octets > (size_t(1536) << 20))) {
                octets -= taille(gardees.front().image.get());
                gardees.pop_front();
                debut = false;
            }
        }
        if (gardees.empty())
            return {};
        auto i = std::upper_bound(gardees.begin(), gardees.end(), t + 1e-4, [](double x, const Brute &b) { return x < b.t; });
        return i == gardees.begin() ? i->image : std::prev(i)->image;
    }
    static size_t taille(const AVFrame *f)
    {
        return size_t(std::max(0, av_image_get_buffer_size(AVPixelFormat(f->format), f->width, f->height, 1)));
    }

    QMutex verrou;
    LecteurVideo lecteur;
    std::deque<Brute> gardees;
    int minimum;                        // images gardées au moins
    size_t octets = 0;
    bool fini = false, debut = false;   // debut : gardees commence à la première image du fichier
    // pour choisir le lecteur sans attendre qu'il ait fini (protégés par VideosPartagees::m_verrou)
    double vise = 0;
    quint64 usage = 0;
};

VideosPartagees::VideosPartagees(int images) : m_images(images) {}
VideosPartagees::~VideosPartagees() = default;

QImage VideosPartagees::image(const QString &fichier, double t)
{
    std::shared_ptr<Suite> s;
    {
        QMutexLocker v(&m_verrou);
        auto &l = m_suites[fichier];
        // celui qui est déjà par là ; sinon un nouveau (le même fichier peut servir à plusieurs endroits), sinon le plus ancien
        double mieux = 3.0;
        for (const auto &x : l)
            if (const double d = std::abs(x->vise - t); d < mieux) {
                mieux = d;
                s = x;
            }
        if (!s && l.size() < 4) {
            s = std::make_shared<Suite>(fichier, m_images);
            l.push_back(s);
        }
        if (!s)
            s = *std::min_element(l.begin(), l.end(), [](const auto &a, const auto &b) { return a->usage < b->usage; });
        s->vise = t;
        s->usage = ++m_usage;
    }
    std::shared_ptr<AVFrame> brute;
    {
        QMutexLocker v(&s->verrou);
        brute = s->prendre(t);
    }
    if (!brute)
        return {};
    // copie de la référence : la conversion change un instant les réglages de couleur de l'image
    std::unique_ptr<AVFrame, void (*)(AVFrame *)> f(av_frame_clone(brute.get()), [](AVFrame *x) { av_frame_free(&x); });
    static thread_local Convertisseur conv(1);
    return f ? conv.convertir(f.get(), s->lecteur.rotation()) : QImage();
}

// ================================================================== son
namespace {

struct SonDecode {
    std::once_flag fait;
    std::atomic<bool> pret{false}, lance{false};
    std::shared_ptr<const QVector<float>> donnees;
};

QMutex verrouSons;
QHash<QString, std::shared_ptr<SonDecode>> sons;

std::shared_ptr<const QVector<float>> decoderSon(const QString &fichier)
{
    auto vide = std::make_shared<const QVector<float>>();
    AVFormatContext *fc = nullptr;
    if (avformat_open_input(&fc, cheminFf(fichier).constData(), nullptr, nullptr) < 0)
        return vide;
    avformat_find_stream_info(fc, nullptr);
    const int sa = av_find_best_stream(fc, AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
    if (sa < 0) {
        avformat_close_input(&fc);
        return vide;
    }
    for (unsigned i = 0; i < fc->nb_streams; ++i)
        if (int(i) != sa)
            fc->streams[i]->discard = AVDISCARD_ALL;
    AVStream *s = fc->streams[sa];
    const AVCodec *codec = avcodec_find_decoder(s->codecpar->codec_id);
    AVCodecContext *cc = codec ? avcodec_alloc_context3(codec) : nullptr;
    if (!cc || avcodec_parameters_to_context(cc, s->codecpar) < 0 || avcodec_open2(cc, codec, nullptr) < 0) {
        avcodec_free_context(&cc);
        avformat_close_input(&fc);
        return vide;
    }
    const double tb = av_q2d(s->time_base);
    const double debutFlux = s->start_time != AV_NOPTS_VALUE ? s->start_time * tb : 0;
    auto out = std::make_shared<QVector<float>>();
    if (fc->duration > 0)
        out->reserve(int(std::min<double>(fc->duration / double(AV_TIME_BASE) * FREQUENCE_SON * 2 + 4096, 1.5e9)));
    SwrContext *swr = nullptr;
    AVChannelLayout stereo = AV_CHANNEL_LAYOUT_STEREO;
    AVPacket *pkt = av_packet_alloc();
    AVFrame *fr = av_frame_alloc();
    bool premier = true;
    auto recevoir = [&] {
        while (avcodec_receive_frame(cc, fr) >= 0) {
            if (!swr) {
                AVChannelLayout entree;
                if (fr->ch_layout.order == AV_CHANNEL_ORDER_UNSPEC || fr->ch_layout.nb_channels <= 0)
                    av_channel_layout_default(&entree, std::max(1, fr->ch_layout.nb_channels));
                else
                    av_channel_layout_copy(&entree, &fr->ch_layout);
                swr_alloc_set_opts2(&swr, &stereo, AV_SAMPLE_FMT_FLT, FREQUENCE_SON, &entree, AVSampleFormat(fr->format),
                                    fr->sample_rate, 0, nullptr);
                av_channel_layout_uninit(&entree);
                if (!swr || swr_init(swr) < 0) {
                    swr_free(&swr);
                    av_frame_unref(fr);
                    return;
                }
            }
            if (premier) {                         // son qui commence après le début du fichier : silence avant
                premier = false;
                const int64_t pts = fr->best_effort_timestamp;
                if (pts != AV_NOPTS_VALUE) {
                    const double d = pts * tb - debutFlux;
                    if (d > 0.001 && d < 60)
                        out->resize(int(d * FREQUENCE_SON) * 2, 0.f);
                }
            }
            const int max = swr_get_out_samples(swr, fr->nb_samples);
            const qsizetype base = out->size();
            out->resize(base + qsizetype(max) * 2);
            uint8_t *dst = reinterpret_cast<uint8_t *>(out->data() + base);
            const int n = swr_convert(swr, &dst, max, const_cast<const uint8_t **>(fr->extended_data), fr->nb_samples);
            out->resize(base + qsizetype(std::max(0, n)) * 2);
            av_frame_unref(fr);
        }
    };
    while (av_read_frame(fc, pkt) >= 0) {
        if (pkt->stream_index == sa && avcodec_send_packet(cc, pkt) >= 0)
            recevoir();
        av_packet_unref(pkt);
    }
    avcodec_send_packet(cc, nullptr);
    recevoir();
    if (swr) {
        const qsizetype base = out->size();
        out->resize(base + 4096 * 2);
        uint8_t *dst = reinterpret_cast<uint8_t *>(out->data() + base);
        const int n = swr_convert(swr, &dst, 4096, nullptr, 0);
        out->resize(base + qsizetype(std::max(0, n)) * 2);
    }
    swr_free(&swr);
    av_frame_free(&fr);
    av_packet_free(&pkt);
    avcodec_free_context(&cc);
    avformat_close_input(&fc);
    out->squeeze();
    return out;
}

} // namespace

std::shared_ptr<const QVector<float>> sonDe(const QString &fichier, bool attendre)
{
    std::shared_ptr<SonDecode> s;
    {
        QMutexLocker v(&verrouSons);
        auto &x = sons[fichier];
        if (!x)
            x = std::make_shared<SonDecode>();
        s = x;
    }
    if (!attendre && !s->pret) {
        static const auto vide = std::make_shared<const QVector<float>>();
        if (!s->lance.exchange(true))
            prechaufferSon(fichier);
        return vide;
    }
    s->lance = true;
    std::call_once(s->fait, [&] {
        s->donnees = decoderSon(fichier);
        s->pret = true;
    });
    return s->donnees;
}

bool sonPret(const QString &fichier)
{
    QMutexLocker v(&verrouSons);
    const auto s = sons.value(fichier);
    return s && s->pret;
}

std::shared_ptr<const QVector<float>> cretesSon(const QString &fichier)
{
    static QMutex verrou;
    static QHash<QString, std::shared_ptr<const QVector<float>>> faites;
    {
        QMutexLocker v(&verrou);
        if (auto c = faites.value(fichier))
            return c;
    }
    if (!sonPret(fichier)) {
        sonDe(fichier, false);                     // lance le décodage
        return {};
    }
    const auto son = sonDe(fichier);
    auto c = std::make_shared<QVector<float>>();
    const int pas = FREQUENCE_SON / 100;
    const qsizetype n = son->size() / 2;
    c->resize((n + pas - 1) / pas);
    const float *x = son->constData();
    for (qsizetype i = 0; i < c->size(); ++i) {
        float m = 0;
        const qsizetype fin = std::min(n, (i + 1) * pas);
        for (qsizetype j = i * pas; j < fin; ++j)
            m = std::max(m, std::abs(x[2 * j] + x[2 * j + 1]) * 0.5f);
        (*c)[i] = std::min(1.f, m);
    }
    QMutexLocker v(&verrou);
    faites.insert(fichier, c);
    return c;
}

void prechaufferSon(const QString &fichier)
{
    std::thread([fichier] { sonDe(fichier); }).detach();
}

bool aDuSon(const Projet &p, const Composition &c, int profondeur)
{
    for (const Calque &k : c.calques) {
        if (!k.son)
            continue;
        if ((k.genre == Genre::Son || k.genre == Genre::Video)) {
            const Media *m = p.media(k.fichier);
            if (m ? m->audio : !sonDe(k.fichier)->isEmpty())
                return true;
        }
        if (k.genre == Genre::Composition && profondeur < 16)
            if (const Composition *s = p.composition(k.fichier); s && aDuSon(p, *s, profondeur + 1))
                return true;
    }
    return false;
}

void mixerSon(const Projet &p, const Composition &c, double t0, int n, float *sortie, int profondeur, bool attendre)
{
    if (profondeur == 0)
        std::fill(sortie, sortie + 2 * qsizetype(n), 0.f);
    const double t1 = t0 + double(n) / FREQUENCE_SON;
    bool solo = false;
    for (const Calque &k : c.calques)
        solo |= k.solo;
    for (const Calque &k : c.calques) {
        if (!k.son || (solo && !k.solo) || k.sortie <= t0 || k.entree >= t1)
            continue;
        // partie du morceau où le calque est actif
        const int a = std::clamp(int(std::ceil((k.entree - t0) * FREQUENCE_SON)), 0, n);
        const int b = std::clamp(int(std::ceil((k.sortie - t0) * FREQUENCE_SON)), 0, n);
        if (b <= a)
            continue;
        if (k.genre != Genre::Son && k.genre != Genre::Video && k.genre != Genre::Composition)
            continue;
        if (k.genre == Genre::Composition && profondeur >= 16)
            continue;
        // source : son décodé du fichier, ou son de la composition imbriquée (mélangé à la demande)
        std::shared_ptr<const QVector<float>> son;
        const Composition *sc = nullptr;
        if (k.genre == Genre::Composition) {
            sc = p.composition(k.fichier);
            if (!sc)
                continue;
        } else {
            son = sonDe(k.fichier, attendre);
            if (son->size() / 2 == 0)
                continue;
        }
        // par paquets de 256 échantillons : volume (animé) et temps de la source (vitesse, lecture inversée,
        // remappage) calculés aux deux bouts, en ligne droite entre les deux
        for (int i = a; i < b; i += 256) {
            const int j = std::min(b, i + 256);
            const double ta = t0 + double(i) / FREQUENCE_SON, tb = t0 + double(j) / FREQUENCE_SON;
            const double ga = k.volume.a1(ta) <= -60 ? 0 : std::pow(10.0, k.volume.a1(ta) / 20.0);
            const double gb = k.volume.a1(tb) <= -60 ? 0 : std::pow(10.0, k.volume.a1(tb) / 20.0);
            if (ga == 0 && gb == 0)
                continue;
            const double sa = k.tempsSource(ta) * FREQUENCE_SON, sb = k.tempsSource(tb) * FREQUENCE_SON;
            // échantillons de la source couverts par le paquet (dans l'ordre où ils sont lus)
            const float *src = nullptr;
            qsizetype total = 0, origine = 0;
            QVector<float> tampon;
            if (son) {
                src = son->constData();
                total = son->size() / 2;
            } else {
                origine = qsizetype(std::floor(std::min(sa, sb))) - 1;
                const qsizetype m = qsizetype(std::ceil(std::max(sa, sb))) + 2 - origine;
                tampon.assign(2 * m, 0.f);
                mixerSon(p, *sc, double(origine) / FREQUENCE_SON, int(m), tampon.data(), profondeur + 1, attendre);
                src = tampon.constData();
                total = m;
            }
            const bool direct = !k.tempsModifie();
            for (int x = i; x < j; ++x) {
                const double u = double(x - i) / double(j - i);
                const float g = float(ga + (gb - ga) * u);
                const double pos = sa + (sb - sa) * u - double(origine);
                float l, rr;
                if (direct) {                       // vitesse normale : l'échantillon tel quel
                    const qsizetype q = qsizetype(std::llround(pos));
                    if (q < 0 || q >= total)
                        continue;
                    l = src[2 * q];
                    rr = src[2 * q + 1];
                } else {                            // entre deux échantillons : en ligne droite
                    const qsizetype q = qsizetype(std::floor(pos));
                    if (q < 0 || q + 1 >= total)
                        continue;
                    const float f = float(pos - double(q));
                    l = src[2 * q] + (src[2 * q + 2] - src[2 * q]) * f;
                    rr = src[2 * q + 1] + (src[2 * q + 3] - src[2 * q + 1]) * f;
                }
                sortie[2 * qsizetype(x)] += l * g;
                sortie[2 * qsizetype(x) + 1] += rr * g;
            }
        }
    }
    if (profondeur == 0)                            // jamais au-delà de 0 dB (pas de craquement)
        for (qsizetype i = 0; i < 2 * qsizetype(n); ++i)
            sortie[i] = std::clamp(sortie[i], -1.f, 1.f);
}

void journalFFmpeg()
{
    av_log_set_callback([](void *avcl, int niveau, const char *format, va_list args) {
        // en mode dépannage : aussi les avertissements et messages ordinaires de FFmpeg
        if (niveau > AV_LOG_ERROR && (niveau > AV_LOG_INFO || !jb::detail()))
            return;
        char texte[2048];
        std::vsnprintf(texte, sizeof texte, format, args);
        size_t n = std::strlen(texte);
        while (n > 0 && (texte[n - 1] == '\n' || texte[n - 1] == '\r'))
            texte[--n] = 0;
        if (n == 0)
            return;
        const AVClass *c = avcl ? *static_cast<AVClass **>(avcl) : nullptr;
        jb::ecrire(jb::Partie::Medias, niveau <= AV_LOG_ERROR ? jb::Niveau::Erreur : jb::Niveau::Detail, "FFmpeg %s : %s",
                   c ? c->class_name : "", texte);
    });
}

} // namespace motion
