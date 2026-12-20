// Pruebas del motor (src/core). Generan sus propios archivos de prueba con ffmpeg
// (tonos y barras de color), así que necesitan ffmpeg y ffprobe en el PATH o junto
// al ejecutable de las pruebas. Ejecutar:  build\windows\batcut_tests.exe  o  ctest.

#include "core/BatchJob.h"
#include "core/ExportJob.h"
#include "core/FfmpegCommands.h"
#include "core/FfmpegTools.h"
#include "core/Formats.h"
#include "core/MediaProbe.h"
#include "core/Waveform.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

namespace {

struct Output
{
    QStringList codecs;   // códecs de las pistas, en orden
    double duration = 0.0;
    int width = 0;
    int height = 0;
};

} // namespace

class CoreTests : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }

    bool ffmpeg(const QStringList &args)
    {
        QProcess p;
        FfmpegTools::prepare(&p);
        p.start(FfmpegTools::ffmpeg(), QStringList{QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-y")} + args);
        if (!p.waitForFinished(120000) || p.exitCode() != 0) {
            qWarning().noquote() << p.readAllStandardError();
            return false;
        }
        return true;
    }

    Output inspect(const QString &file)
    {
        QProcess p;
        FfmpegTools::prepare(&p);
        p.start(FfmpegTools::ffprobe(), {QStringLiteral("-v"), QStringLiteral("error"), QStringLiteral("-print_format"),
                                         QStringLiteral("json"), QStringLiteral("-show_format"),
                                         QStringLiteral("-show_streams"), file});
        p.waitForFinished(30000);
        const QJsonObject root = QJsonDocument::fromJson(p.readAllStandardOutput()).object();
        Output out;
        for (const QJsonValue &v : root.value(QStringLiteral("streams")).toArray()) {
            const QJsonObject s = v.toObject();
            out.codecs << s.value(QStringLiteral("codec_name")).toString();
            if (s.value(QStringLiteral("codec_type")).toString() == QLatin1String("video")) {
                out.width = s.value(QStringLiteral("width")).toInt();
                out.height = s.value(QStringLiteral("height")).toInt();
            }
        }
        out.duration = root.value(QStringLiteral("format")).toObject().value(QStringLiteral("duration")).toString().toDouble();
        return out;
    }

    // Ejecuta un ExportJob hasta el final
    ExportJob::Result run(const QList<QStringList> &attempts, const QString &output, double duration,
                          QString *error = nullptr)
    {
        ExportJob job;
        QSignalSpy spy(&job, &ExportJob::finished);
        job.start(attempts, output, duration);
        if (spy.isEmpty() && !spy.wait(120000))
            return ExportJob::Result::Failed;
        if (error)
            *error = spy.first().at(1).toString();
        return spy.first().at(0).value<ExportJob::Result>();
    }

    static QStringList leftovers(const QString &folder)
    {
        return QDir(folder).entryList({QStringLiteral("*.batcut-tmp*")}, QDir::Files | QDir::Hidden);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QVERIFY2(FfmpegTools::available(), "Hacen falta ffmpeg y ffprobe en el PATH");
        QVERIFY(m_dir.isValid());
        const QString tone = QStringLiteral("sine=frequency=440:duration=6");
        // Audio base estéreo
        QVERIFY(ffmpeg({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), tone, QStringLiteral("-f"),
                        QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("sine=frequency=660:duration=6"),
                        QStringLiteral("-filter_complex"), QStringLiteral("amerge=inputs=2"), QStringLiteral("-ar"),
                        QStringLiteral("44100"), path(QStringLiteral("in.wav"))}));
        QVERIFY(ffmpeg({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"),
                        QStringLiteral("color=red:s=64x64:d=1"), QStringLiteral("-frames:v"), QStringLiteral("1"),
                        path(QStringLiteral("cover.png"))}));
        // MP3 y M4A con carátula (un "vídeo" que no debe contar)
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-i"), path(QStringLiteral("cover.png")),
                        QStringLiteral("-map"), QStringLiteral("0"), QStringLiteral("-map"), QStringLiteral("1"),
                        QStringLiteral("-c:a"), QStringLiteral("libmp3lame"), QStringLiteral("-c:v"), QStringLiteral("mjpeg"),
                        QStringLiteral("-disposition:v"), QStringLiteral("attached_pic"), path(QStringLiteral("in.mp3"))}));
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-i"), path(QStringLiteral("cover.png")),
                        QStringLiteral("-map"), QStringLiteral("0"), QStringLiteral("-map"), QStringLiteral("1"),
                        QStringLiteral("-c:a"), QStringLiteral("aac"), QStringLiteral("-c:v"), QStringLiteral("png"),
                        QStringLiteral("-disposition:v"), QStringLiteral("attached_pic"), path(QStringLiteral("in.m4a"))}));
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-c:a"), QStringLiteral("libvorbis"), path(QStringLiteral("in.ogg"))}));
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-c:a"), QStringLiteral("flac"), path(QStringLiteral("in.flac"))}));
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-c:a"), QStringLiteral("libopus"), path(QStringLiteral("in.opus"))}));
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-c:a"), QStringLiteral("aac"), path(QStringLiteral("in.aac"))}));
        // WAV de 24 bits
        QVERIFY(ffmpeg({QStringLiteral("-i"), path(QStringLiteral("in.wav")), QStringLiteral("-c:a"), QStringLiteral("pcm_s24le"), path(QStringLiteral("in24.wav"))}));
        // Vídeos: con fotogramas clave cada 10 s (para el corte rápido), MKV con audio y uno mudo
        QVERIFY(ffmpeg({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("testsrc=s=320x240:r=25:d=12"),
                        QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("sine=frequency=500:duration=12"),
                        QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-g"), QStringLiteral("250"),
                        QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"), QStringLiteral("-c:a"), QStringLiteral("aac"),
                        QStringLiteral("-shortest"), path(QStringLiteral("video.mp4"))}));
        QVERIFY(ffmpeg({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("testsrc=s=320x240:d=6"),
                        QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("sine=frequency=500:duration=6"),
                        QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                        QStringLiteral("-c:a"), QStringLiteral("libvorbis"), QStringLiteral("-shortest"), path(QStringLiteral("video.mkv"))}));
        QVERIFY(ffmpeg({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("testsrc=s=320x240:d=5"),
                        QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                        path(QStringLiteral("mudo.mp4"))}));
        // Archivo dañado con extensión de audio
        QFile broken(path(QStringLiteral("roto.mp3")));
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write(QByteArray(3000, 'x'));
        broken.close();
        QDir(m_dir.path()).mkdir(QStringLiteral("out"));
    }

    // --- Formats --------------------------------------------------------------

    void extensions()
    {
        QCOMPARE(Formats::extensionOf(QStringLiteral("C:/a/Canción.M4A")), QStringLiteral(".m4a"));
        QCOMPARE(Formats::extensionOf(QStringLiteral("x.mkv")), QStringLiteral(".mkv"));
        QCOMPARE(Formats::extensionOf(QStringLiteral("x.avi")), QString());
        QCOMPARE(Formats::extensionOf(QStringLiteral("sin_extension")), QString());
        QVERIFY(Formats::kindOfExtension(QStringLiteral(".opus")) == Formats::Kind::Audio);
        QVERIFY(Formats::kindOfExtension(QStringLiteral(".mp4")) == Formats::Kind::Video);
        QVERIFY(Formats::isLossless(QStringLiteral(".flac")));
        QVERIFY(!Formats::isLossless(QStringLiteral(".mp3")));
    }

    void safeOutputName_data()
    {
        QTest::addColumn<QString>("requested");
        QTest::addColumn<QString>("ext");
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("expected");
        QTest::newRow("vacío") << "" << ".mp4" << "clip.mp4" << "clip_edit.mp4";
        QTest::newRow("extensión repetida") << "a.mp4.mp3" << ".ogg" << "a.mp4" << "a.ogg";
        QTest::newRow("carpetas") << "C:\\x\\y/nombre" << ".mp3" << "s.mp3" << "nombre.mp3";
        QTest::newRow("prohibidos") << "a:b*c?\"<>|" << ".wav" << "s.wav" << "abc.wav";
        QTest::newRow("acentos") << "Mi canción" << ".flac" << "s.flac" << "Mi canción.flac";
        QTest::newRow("solo puntos") << "..." << ".mp3" << "s.mp3" << "salida.mp3";
    }

    void safeOutputName()
    {
        QFETCH(QString, requested);
        QFETCH(QString, ext);
        QFETCH(QString, source);
        QFETCH(QString, expected);
        QCOMPARE(Formats::safeOutputName(requested, ext, source), expected);
    }

    void uniquePath()
    {
        QTemporaryDir dir;
        QCOMPARE(QFileInfo(Formats::uniquePath(dir.path(), QStringLiteral("a.mp3"))).fileName(), QStringLiteral("a.mp3"));
        QVERIFY(QFile(dir.filePath(QStringLiteral("a.mp3"))).open(QIODevice::WriteOnly));
        QCOMPARE(QFileInfo(Formats::uniquePath(dir.path(), QStringLiteral("a.mp3"))).fileName(), QStringLiteral("a (1).mp3"));
        QVERIFY(QFile(dir.filePath(QStringLiteral("a (1).mp3"))).open(QIODevice::WriteOnly));
        QCOMPARE(QFileInfo(Formats::uniquePath(dir.path(), QStringLiteral("a.mp3"))).fileName(), QStringLiteral("a (2).mp3"));
    }

    void collectMediaFiles()
    {
        QTemporaryDir dir;
        QDir root(dir.path());
        QVERIFY(root.mkpath(QStringLiteral("Disco 1/extra")));
        for (const char *name : {"b.mp3", "A.flac", "notas.txt", "Disco 1/02.ogg", "Disco 1/01.m4a",
                                 "Disco 1/extra/clip.MKV", "Disco 1/extra/foto.jpg"}) {
            QFile f(root.filePath(QString::fromUtf8(name)));
            QVERIFY(f.open(QIODevice::WriteOnly));
        }
        int skipped = 0;
        // La carpeta, y además un archivo de dentro repetido: no se duplica
        const QStringList files = Formats::collectMediaFiles({dir.path(), root.filePath(QStringLiteral("b.mp3"))}, &skipped);
        QStringList relative;
        for (const QString &f : files)
            relative << root.relativeFilePath(f);
        QCOMPARE(relative, (QStringList{QStringLiteral("A.flac"), QStringLiteral("b.mp3"), QStringLiteral("Disco 1/01.m4a"),
                                        QStringLiteral("Disco 1/02.ogg"), QStringLiteral("Disco 1/extra/clip.MKV")}));
        QCOMPARE(skipped, 2);
    }

    void ranges()
    {
        double s = 1, e = 3;
        QString error;
        QVERIFY(Formats::validateRange(&s, &e, 10, &error));
        s = 1; e = 10.15;
        QVERIFY(Formats::validateRange(&s, &e, 10, &error));
        QCOMPARE(e, 10.0);
        s = 1; e = 11;
        QVERIFY(!Formats::validateRange(&s, &e, 10, &error));
        s = 10; e = 10.1;
        QVERIFY(!Formats::validateRange(&s, &e, 10, &error));
        s = 2; e = 2.01;
        QVERIFY(!Formats::validateRange(&s, &e, 10, &error));
        QCOMPARE(Formats::normalizeHeight(0, 1080, &error), 0);
        QCOMPARE(Formats::normalizeHeight(1080, 1080, &error), 0);
        QCOMPARE(Formats::normalizeHeight(721, 1080, &error), 720);
        QCOMPARE(Formats::normalizeHeight(32, 1080, &error), -1);
        QCOMPARE(Formats::formatClock(65.25), QStringLiteral("1:05.25"));
        QCOMPARE(Formats::formatClock(3723.5), QStringLiteral("1:02:03.50"));
    }

    // --- MediaProbe -----------------------------------------------------------

    void probe_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("kind");
        QTest::addColumn<int>("channels");
        QTest::addColumn<double>("duration");
        for (const char *name : {"in.mp3", "in.m4a", "in.ogg", "in.wav", "in.flac", "in.opus", "in.aac"})
            QTest::newRow(name) << QString::fromLatin1(name) << int(Formats::Kind::Audio) << 2 << 6.0;
        QTest::newRow("video.mp4") << "video.mp4" << int(Formats::Kind::Video) << 1 << 12.0;
        QTest::newRow("video.mkv") << "video.mkv" << int(Formats::Kind::Video) << 1 << 6.0;
        QTest::newRow("mudo.mp4") << "mudo.mp4" << int(Formats::Kind::Video) << 0 << 5.0;
    }

    void probe()
    {
        QFETCH(QString, file);
        QFETCH(int, kind);
        QFETCH(int, channels);
        QFETCH(double, duration);
        MediaInfo info;
        QString error;
        QVERIFY2(MediaProbe::probe(path(file), &info, &error), qPrintable(error));
        QCOMPARE(int(info.kind), kind);
        QCOMPARE(info.channels, channels);
        QVERIFY2(qAbs(info.duration - duration) < 0.25, qPrintable(QString::number(info.duration)));
        if (kind == int(Formats::Kind::Video)) {
            QCOMPARE(info.width, 320);
            QCOMPARE(info.height, 240);
        } else {
            QCOMPARE(info.width, 0);   // la carátula no cuenta como vídeo
            QVERIFY(info.sampleRate > 0);
        }
    }

    void probeErrors()
    {
        MediaInfo info;
        QString error;
        QVERIFY(!MediaProbe::probe(path(QStringLiteral("roto.mp3")), &info, &error));
        QVERIFY2(error.contains(QStringLiteral("dañado")), qPrintable(error));
        QVERIFY(!error.contains(m_dir.path()));   // sin rutas internas
        QVERIFY(!MediaProbe::probe(path(QStringLiteral("no-existe.mp3")), &info, &error));
        QVERIFY(!MediaProbe::probe(path(QStringLiteral("cover.png")), &info, &error));
        QVERIFY(MediaProbe::probe(path(QStringLiteral("in24.wav")), &info, &error));
        QCOMPARE(info.bitsPerSample, 24);
    }

    void probeAsync()
    {
        bool called = false;
        MediaInfo result;
        MediaProbe::probeAsync(this, path(QStringLiteral("in.ogg")), [&](bool ok, const MediaInfo &info, const QString &) {
            called = ok;
            result = info;
        });
        QTRY_VERIFY_WITH_TIMEOUT(called, 10000);
        QCOMPARE(result.audioCodec, QStringLiteral("vorbis"));
    }

    // --- Conversión y corte de audio ------------------------------------------

    void audioConversions_data()
    {
        QTest::addColumn<QString>("input");
        QTest::addColumn<QString>("output");
        QTest::addColumn<QString>("codec");
        const QStringList inputs = {QStringLiteral("mp3"), QStringLiteral("m4a"), QStringLiteral("ogg"), QStringLiteral("wav"),
                                    QStringLiteral("flac"), QStringLiteral("opus"), QStringLiteral("aac")};
        const QList<QPair<QString, QString>> outputs = {{QStringLiteral(".mp3"), QStringLiteral("mp3")},
                                                        {QStringLiteral(".m4a"), QStringLiteral("aac")},
                                                        {QStringLiteral(".ogg"), QStringLiteral("vorbis")},
                                                        {QStringLiteral(".wav"), QStringLiteral("pcm_s16le")},
                                                        {QStringLiteral(".flac"), QStringLiteral("flac")}};
        for (const QString &in : inputs)
            for (const auto &out : outputs)
                QTest::newRow(qPrintable(in + QStringLiteral(" -> ") + out.first)) << in << out.first << out.second;
    }

    void audioConversions()
    {
        QFETCH(QString, input);
        QFETCH(QString, output);
        QFETCH(QString, codec);
        FfmpegCommands::AudioOptions o;
        o.start = 1.0;
        o.duration = 2.5;
        o.inputExtension = QLatin1Char('.') + input;
        o.outputExtension = output;
        o.bitrate = 128;
        const QString src = path(QStringLiteral("in.") + input);
        const QString dst = path(QStringLiteral("out/conv_%1%2").arg(input, output));
        QString error;
        QCOMPARE(run(FfmpegCommands::audioAttempts(src, dst, o), dst, o.duration, &error), ExportJob::Result::Done);
        const Output out = inspect(dst);
        QCOMPARE(out.codecs, QStringList{codec});
        QVERIFY2(qAbs(out.duration - 2.5) < 0.1, qPrintable(QString::number(out.duration)));
    }

    void audioCopy()
    {
        // Mismo formato con pérdida y sin "exacto": se copia sin recodificar
        FfmpegCommands::AudioOptions o;
        o.start = 1.0;
        o.duration = 2.5;
        o.inputExtension = o.outputExtension = QStringLiteral(".m4a");
        o.exact = false;
        QVERIFY(FfmpegCommands::audioCopies(o));
        const QString dst = path(QStringLiteral("out/copia.m4a"));
        QCOMPARE(run(FfmpegCommands::audioAttempts(path(QStringLiteral("in.m4a")), dst, o), dst, 2.5), ExportJob::Result::Done);
        QVERIFY(qAbs(inspect(dst).duration - 2.5) < 0.1);
        // FLAC nunca se copia: así la cabecera tiene la duración correcta
        o.inputExtension = o.outputExtension = QStringLiteral(".flac");
        QVERIFY(!FfmpegCommands::audioCopies(o));
        const QString flac = path(QStringLiteral("out/copia.flac"));
        QCOMPARE(run(FfmpegCommands::audioAttempts(path(QStringLiteral("in.flac")), flac, o), flac, 2.5), ExportJob::Result::Done);
        QVERIFY(qAbs(inspect(flac).duration - 2.5) < 0.05);
    }

    void wav24()
    {
        FfmpegCommands::AudioOptions o;
        o.wholeFile = true;
        o.duration = 6;
        o.inputExtension = QStringLiteral(".wav");
        o.outputExtension = QStringLiteral(".wav");
        o.highBitDepth = true;
        const QString dst = path(QStringLiteral("out/alta.wav"));
        QCOMPARE(run(FfmpegCommands::audioAttempts(path(QStringLiteral("in24.wav")), dst, o), dst, 6), ExportJob::Result::Done);
        QCOMPARE(inspect(dst).codecs, QStringList{QStringLiteral("pcm_s24le")});
    }

    // --- Vídeo ----------------------------------------------------------------

    void videoFastCutKeepsPicture()
    {
        // Fallo de la versión web: un corte rápido sin fotograma clave dentro salía sin imagen
        FfmpegCommands::VideoOptions o;
        o.start = 1.0;
        o.duration = 2.0;
        o.extension = QStringLiteral(".mp4");
        o.exact = false;
        QVERIFY(!FfmpegCommands::videoReencodes(o));
        const QString dst = path(QStringLiteral("out/rapido.mp4"));
        QCOMPARE(run(FfmpegCommands::videoAttempts(path(QStringLiteral("video.mp4")), dst, o), dst, 2), ExportJob::Result::Done);
        const Output out = inspect(dst);
        QVERIFY2(out.codecs.contains(QStringLiteral("h264")), qPrintable(out.codecs.join(QLatin1Char(','))));
        QVERIFY(out.codecs.contains(QStringLiteral("aac")));
    }

    void videoExactAndScale_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<int>("height");
        QTest::addColumn<int>("expectedWidth");
        QTest::addColumn<int>("expectedHeight");
        QTest::newRow("mp4 exacto") << "video.mp4" << 0 << 320 << 240;
        QTest::newRow("mp4 a 120") << "video.mp4" << 120 << 160 << 120;
        QTest::newRow("mkv a 480") << "video.mkv" << 480 << 640 << 480;
    }

    void videoExactAndScale()
    {
        QFETCH(QString, file);
        QFETCH(int, height);
        QFETCH(int, expectedWidth);
        QFETCH(int, expectedHeight);
        FfmpegCommands::VideoOptions o;
        o.start = 1.0;
        o.duration = 3.0;
        o.height = height;
        o.extension = Formats::extensionOf(file);
        const QString dst = path(QStringLiteral("out/exacto_%1_%2%3").arg(QFileInfo(file).baseName()).arg(height).arg(o.extension));
        QCOMPARE(run(FfmpegCommands::videoAttempts(path(file), dst, o), dst, 3), ExportJob::Result::Done);
        const Output out = inspect(dst);
        QCOMPARE(out.codecs.first(), QStringLiteral("h264"));
        QCOMPARE(out.codecs.size(), 2);
        QCOMPARE(out.width, expectedWidth);
        QCOMPARE(out.height, expectedHeight);
        QVERIFY2(qAbs(out.duration - 3.0) < 0.15, qPrintable(QString::number(out.duration)));
    }

    void extractAudioFromVideo_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("output");
        for (const char *file : {"video.mp4", "video.mkv"})
            for (const QString &out : Formats::audioOutputs())
                QTest::newRow(qPrintable(QString::fromLatin1(file) + QStringLiteral(" -> ") + out)) << QString::fromLatin1(file) << out;
    }

    void extractAudioFromVideo()
    {
        QFETCH(QString, file);
        QFETCH(QString, output);
        FfmpegCommands::AudioOptions o;
        o.start = 1.0;
        o.duration = 3.0;
        o.inputExtension = Formats::extensionOf(file);
        o.outputExtension = output;
        const QString dst = path(QStringLiteral("out/extraido_%1%2").arg(QFileInfo(file).suffix(), output));
        QCOMPARE(run(FfmpegCommands::audioAttempts(path(file), dst, o), dst, 3), ExportJob::Result::Done);
        const Output out = inspect(dst);
        QCOMPARE(out.codecs.size(), 1);   // solo audio
        QVERIFY(qAbs(out.duration - 3.0) < 0.1);
    }

    // --- ExportJob ------------------------------------------------------------

    void exportFailsCleanly()
    {
        // Vídeo mudo → solo audio: ffmpeg falla y no queda ningún archivo
        FfmpegCommands::AudioOptions o;
        o.start = 0;
        o.duration = 2;
        o.inputExtension = QStringLiteral(".mp4");
        o.outputExtension = QStringLiteral(".mp3");
        const QString dst = path(QStringLiteral("out/mudo.mp3"));
        QString error;
        QCOMPARE(run(FfmpegCommands::audioAttempts(path(QStringLiteral("mudo.mp4")), dst, o), dst, 2, &error),
                 ExportJob::Result::Failed);
        QVERIFY2(error.contains(QStringLiteral("video sin audio")), qPrintable(error));
        QVERIFY(!QFileInfo::exists(dst));
        QVERIFY(leftovers(path(QStringLiteral("out"))).isEmpty());
    }

    void exportReplacesExisting()
    {
        const QString dst = path(QStringLiteral("out/existente.mp3"));
        QFile f(dst);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("viejo");
        f.close();
        FfmpegCommands::AudioOptions o;
        o.start = 0;
        o.duration = 1;
        o.inputExtension = QStringLiteral(".wav");
        o.outputExtension = QStringLiteral(".mp3");
        QCOMPARE(run(FfmpegCommands::audioAttempts(path(QStringLiteral("in.wav")), dst, o), dst, 1), ExportJob::Result::Done);
        QVERIFY(QFileInfo(dst).size() > 1000);
    }

    void exportCancel()
    {
        // Un vídeo largo recodificado lentamente: da tiempo a cancelar
        const QString longVideo = path(QStringLiteral("largo.mkv"));
        QVERIFY(ffmpeg({QStringLiteral("-f"), QStringLiteral("lavfi"), QStringLiteral("-i"), QStringLiteral("testsrc=s=1280x720:d=120"),
                        QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-preset"), QStringLiteral("ultrafast"),
                        longVideo}));
        FfmpegCommands::VideoOptions o;
        o.start = 0;
        o.duration = 120;
        o.height = 1080;
        o.extension = QStringLiteral(".mkv");
        const QString dst = path(QStringLiteral("out/cancelado.mkv"));
        ExportJob job;
        QSignalSpy progress(&job, &ExportJob::progress);
        QSignalSpy finished(&job, &ExportJob::finished);
        job.start(FfmpegCommands::videoAttempts(longVideo, dst, o), dst, 120);
        QVERIFY(job.isRunning());
        QTRY_VERIFY_WITH_TIMEOUT(!progress.isEmpty(), 30000);
        job.cancel();
        QTRY_VERIFY_WITH_TIMEOUT(!finished.isEmpty(), 10000);
        QCOMPARE(finished.first().at(0).value<ExportJob::Result>(), ExportJob::Result::Cancelled);
        QVERIFY(!QFileInfo::exists(dst));
        QVERIFY(leftovers(path(QStringLiteral("out"))).isEmpty());
    }

    void friendlyError()
    {
        const QString noStream = QStringLiteral("ffmpeg version 7\n  configuration: --x\nStream map '0:a:0' matches no streams.\n"
                                                "Error opening output files: Invalid argument\n");
        QVERIFY(ExportJob::friendlyError(noStream).contains(QStringLiteral("video sin audio")));
        QVERIFY(ExportJob::friendlyError(QStringLiteral("Unknown encoder 'libfoo'")).contains(QStringLiteral("libfoo")));
        QCOMPARE(ExportJob::friendlyError(QStringLiteral("ffmpeg version 7\nalgo raro\nOtra línea\n")),
                 QStringLiteral("No se pudo exportar el archivo. Otra línea"));
        QCOMPARE(ExportJob::friendlyError(QString()),
                 QStringLiteral("No se pudo exportar el archivo. ffmpeg no pudo crear el archivo."));
    }

    // --- Waveform -------------------------------------------------------------

    void waveform_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<bool>("ok");
        QTest::addColumn<int>("bins");
        QTest::newRow("wav 6 s") << "in.wav" << true << 300;
        QTest::newRow("mp3 con carátula") << "in.mp3" << true << 300;
        QTest::newRow("audio de un vídeo de 12 s") << "video.mp4" << true << 600;
        QTest::newRow("vídeo mudo") << "mudo.mp4" << false << 0;
    }

    void waveform()
    {
        QFETCH(QString, file);
        QFETCH(bool, ok);
        QFETCH(int, bins);
        Waveform wave;
        QSignalSpy finished(&wave, &Waveform::finished);
        wave.start(path(file));
        QVERIFY(finished.wait(30000));
        QCOMPARE(finished.first().at(0).toBool(), ok);
        if (!ok)
            return;
        const QVector<float> &peaks = wave.peaks();
        QVERIFY2(qAbs(peaks.size() - bins) <= 3, qPrintable(QString::number(peaks.size())));
        QCOMPARE(*std::max_element(peaks.cbegin(), peaks.cend()), 1.0f);
        QVERIFY(*std::min_element(peaks.cbegin(), peaks.cend()) >= 0.0f);
    }

    // --- BatchJob -------------------------------------------------------------

    void batchToFolder()
    {
        QTemporaryDir dest;
        QFile existing(dest.filePath(QStringLiteral("in.mp3")));
        QVERIFY(existing.open(QIODevice::WriteOnly));   // ya existe: no se sobrescribe
        existing.close();
        const QStringList files = {path(QStringLiteral("in.m4a")), path(QStringLiteral("in.ogg")), path(QStringLiteral("roto.mp3")),
                                   path(QStringLiteral("video.mkv")), path(QStringLiteral("mudo.mp4")), path(QStringLiteral("in.flac"))};
        BatchJob::Options options;
        options.outputExtension = QStringLiteral(".mp3");
        options.bitrate = 160;
        options.destination = dest.path();
        BatchJob batch(files, options);
        QSignalSpy finished(&batch, &BatchJob::finished);
        batch.start();
        QVERIFY(finished.wait(120000));
        QCOMPARE(finished.first().at(0).toInt(), 4);   // convertidos
        QCOMPARE(finished.first().at(1).toInt(), 2);   // con error
        QCOMPARE(finished.first().at(2).toBool(), false);

        const QList<BatchJob::Item> &items = batch.items();
        QCOMPARE(QFileInfo(items[0].output).fileName(), QStringLiteral("in (1).mp3"));
        QCOMPARE(QFileInfo(items[1].output).fileName(), QStringLiteral("in (2).mp3"));
        QCOMPARE(items[2].state, BatchJob::State::Failed);
        QVERIFY(items[2].error.contains(QStringLiteral("dañado")));
        QCOMPARE(QFileInfo(items[3].output).fileName(), QStringLiteral("video.mp3"));
        QCOMPARE(items[4].state, BatchJob::State::Failed);
        QCOMPARE(items[4].error, QStringLiteral("Este video no tiene pista de audio."));
        QCOMPARE(QFileInfo(items[5].output).fileName(), QStringLiteral("in (3).mp3"));
        QCOMPARE(QFileInfo(dest.filePath(QStringLiteral("in.mp3"))).size(), 0);   // el que ya estaba, intacto
        for (int i : {0, 1, 3, 5}) {
            const Output out = inspect(items[i].output);
            QCOMPARE(out.codecs, QStringList{QStringLiteral("mp3")});
            QVERIFY(out.duration > 5.5);   // archivo completo, sin corte
        }
        QVERIFY(leftovers(dest.path()).isEmpty());
    }

    void batchSameFolderAndCancel()
    {
        // Sin carpeta de destino: junto a cada original
        QTemporaryDir work;
        QVERIFY(QFile::copy(path(QStringLiteral("in.wav")), work.filePath(QStringLiteral("a.wav"))));
        QVERIFY(QFile::copy(path(QStringLiteral("in.wav")), work.filePath(QStringLiteral("b.wav"))));
        BatchJob::Options options;
        options.outputExtension = QStringLiteral(".flac");
        BatchJob batch({work.filePath(QStringLiteral("a.wav")), work.filePath(QStringLiteral("b.wav"))}, options);
        QSignalSpy finished(&batch, &BatchJob::finished);
        batch.start();
        QVERIFY(finished.wait(60000));
        QVERIFY(QFileInfo::exists(work.filePath(QStringLiteral("a.flac"))));
        QVERIFY(QFileInfo::exists(work.filePath(QStringLiteral("b.flac"))));

        // Cancelar en cuanto empieza: los pendientes quedan cancelados
        BatchJob second({work.filePath(QStringLiteral("a.wav")), work.filePath(QStringLiteral("b.wav"))}, options);
        QSignalSpy finished2(&second, &BatchJob::finished);
        second.start();
        second.cancel();
        QVERIFY(finished2.wait(60000));
        QCOMPARE(finished2.first().at(2).toBool(), true);
        QCOMPARE(second.items().last().state, BatchJob::State::Cancelled);
        QVERIFY(leftovers(work.path()).isEmpty());
    }

    void batchBadDestination()
    {
        QString error;
        QVERIFY(!BatchJob::checkDestination(QStringLiteral("relativa"), &error));
        QVERIFY(!BatchJob::checkDestination(path(QStringLiteral("no-existe")), &error));
        QVERIFY(BatchJob::checkDestination(m_dir.path(), &error));
    }
};

QTEST_GUILESS_MAIN(CoreTests)
#include "CoreTests.moc"
