// SPDX-License-Identifier: GPL-3.0-or-later

#include <QTest>

#include "capabilities.h"

using namespace Qt::StringLiterals;

class CapabilitiesTest : public QObject
{
    Q_OBJECT

    static QStringList valuesOf(const QVariantList &list)
    {
        QStringList values;
        for (const QVariant &entry : list)
            values << entry.toMap().value(u"value"_s).toString();
        return values;
    }

private Q_SLOTS:
    void parsesInfo()
    {
        Capabilities capabilities;
        capabilities.parseInfo(
            u"section=system_info\ndisplay_server|wayland\ngsr_version|6.2.4\nsection=gpu_info\nvendor|amd\n"
            "section=video_codecs\nh264\nh264_software\nhevc_hdr\nav1_10bit_vulkan\nsection=image_formats\njpeg\n"
            "section=capture_options\nDP-1|1920x1080\nregion\n/dev/video7|1280x720@30hz|yuyv\n/dev/video7|1280x720@60hz|mjpeg\n"_s);
        QVERIFY(capabilities.isLoaded());
        QCOMPARE(capabilities.gpuVendor(), u"amd"_s);
        QCOMPARE(capabilities.codecNames(), QStringList({u"h264"_s, u"hevc_hdr"_s, u"av1_10bit_vulkan"_s}));
        QCOMPARE(valuesOf(capabilities.sources()), QStringList({u"primary"_s, u"DP-1"_s, u"portal"_s, u"region"_s, u"/dev/video7"_s}));
        QCOMPARE(valuesOf(capabilities.cameraFormats(u"/dev/video7"_s)), QStringList({QString(), u"1280x720@30hz|yuyv"_s, u"1280x720@60hz|mjpeg"_s}));
    }

    void leavesOutDefaultDevices()
    {
        Capabilities capabilities;
        capabilities.parseAudioDevices(u"default_output|Default output\ndefault_input|Default input\nmic|My Mic\n"_s);
        QCOMPARE(valuesOf(capabilities.audioDevices()), {u"device:mic"_s});
    }
};

QTEST_GUILESS_MAIN(CapabilitiesTest)
#include "capabilitiestest.moc"
