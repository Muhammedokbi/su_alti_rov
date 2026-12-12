#include "RovSettings.hpp"

#include <QSettings>

// Organizasyon/uygulama adi main.cpp'deki setOrganizationName/setApplicationName
// ile ayni olmali ki QSettings ayni dosyaya (~/.config/ROV Team/...) yazsin.
namespace {
QSettings makeStore() {
    return QSettings("ROV Team", "Su Altı ROV Kontrol");
}
}

RovSettings RovSettings::load() {
    QSettings s = makeStore();
    RovSettings def; // varsayilanlar struct tanimindan gelir
    RovSettings r;
    r.anaHost       = s.value("ana/host", def.anaHost).toString();
    r.anaBridgePort = static_cast<quint16>(s.value("ana/bridge_port", def.anaBridgePort).toUInt());
    r.anaCamAddr    = s.value("ana/cam_addr", def.anaCamAddr).toString();
    r.miniCamIp     = s.value("mini/cam_ip", def.miniCamIp).toString();
    r.stabGain      = s.value("gains/stabilize", def.stabGain).toFloat();
    r.depthHoldGain = s.value("gains/depth_hold", def.depthHoldGain).toFloat();
    r.imuDeadbandDeg   = s.value("imu/deadband_deg", def.imuDeadbandDeg).toFloat();
    r.imuRollTrimDeg   = s.value("imu/roll_trim_deg", def.imuRollTrimDeg).toFloat();
    r.imuPitchTrimDeg  = s.value("imu/pitch_trim_deg", def.imuPitchTrimDeg).toFloat();
    r.imuInvertRoll    = s.value("imu/invert_roll", def.imuInvertRoll).toBool();
    r.imuInvertPitch   = s.value("imu/invert_pitch", def.imuInvertPitch).toBool();
    r.imuMaxCorrection = s.value("imu/max_correction", def.imuMaxCorrection).toFloat();
    r.llmExport        = s.value("llm/export", def.llmExport).toBool();
    r.llmAllowTorpedo  = s.value("llm/allow_torpedo", def.llmAllowTorpedo).toBool();
    r.llmAllowArm      = s.value("llm/allow_arm", def.llmAllowArm).toBool();
    r.llmAllowMode     = s.value("llm/allow_mode", def.llmAllowMode).toBool();
    r.llmTorpedoGapSec = qMax(3.5f, s.value("llm/torpedo_gap_sec", def.llmTorpedoGapSec).toFloat());
    int legacyNeutral = s.value("control/neutral_us", def.motorNeutralUs[0]).toInt();
    for (int i = 0; i < 8; ++i) {
        const QString key = QString("control/neutral_us_%1").arg(i + 1);
        r.motorNeutralUs[i] = s.value(key, legacyNeutral).toInt();
        // 1465 us was the previous built-in Motor 5 default, not a measured
        // calibration (kalibrasyon.txt). Apply the requested 1474 us value to
        // existing profiles that still contain that old default.
        if (i == 4 && r.motorNeutralUs[i] == 1465) {
            r.motorNeutralUs[i] = 1474;
            s.setValue(key, r.motorNeutralUs[i]);
        }
    }
    r.minUs         = s.value("control/min_us", def.minUs).toInt();
    r.maxUs         = s.value("control/max_us", def.maxUs).toInt();
    int legacyTorpedoMin = s.value("torpedo/min_us", def.torpedoMinUs[0]).toInt();
    int legacyTorpedoNeutral = s.value("torpedo/neutral_us", def.torpedoNeutralUs[0]).toInt();
    int legacyTorpedoMax = s.value("torpedo/max_us", def.torpedoMaxUs[0]).toInt();
    for (int i = 0; i < 3; ++i) {
        r.torpedoMinUs[i]     = s.value(QString("torpedo/min_us_%1").arg(i + 1), legacyTorpedoMin).toInt();
        r.torpedoNeutralUs[i] = s.value(QString("torpedo/neutral_us_%1").arg(i + 1), legacyTorpedoNeutral).toInt();
        r.torpedoMaxUs[i]     = s.value(QString("torpedo/max_us_%1").arg(i + 1), legacyTorpedoMax).toInt();
        // 1880 us was entered as T3's "reverse" pulse in the ARM field.
        // This field is only the ESC's startup/arming pulse; use its neutral
        // value instead. Reverse direction is derived from neutral and max.
        if (i == 2 && r.torpedoMinUs[i] == 1880) {
            r.torpedoMinUs[i] = r.torpedoNeutralUs[i];
            s.setValue(QString("torpedo/min_us_%1").arg(i + 1), r.torpedoMinUs[i]);
        }
        // The old default for torpedo 3's forward/fire pulse was 1642 us.
        // Migrate profiles that still contain that default to its calibrated
        // value; preserve any other operator-entered pulse.
        if (i == 2 && r.torpedoMaxUs[i] == 1642) {
            r.torpedoMaxUs[i] = 1880;
            s.setValue(QString("torpedo/max_us_%1").arg(i + 1), r.torpedoMaxUs[i]);
        }
    }
    return r;
}

void RovSettings::save() const {
    QSettings s = makeStore();
    s.setValue("ana/host", anaHost);
    s.setValue("ana/bridge_port", anaBridgePort);
    s.setValue("ana/cam_addr", anaCamAddr);
    s.setValue("mini/cam_ip", miniCamIp);
    s.setValue("gains/stabilize", stabGain);
    s.setValue("gains/depth_hold", depthHoldGain);
    s.setValue("imu/deadband_deg", imuDeadbandDeg);
    s.setValue("imu/roll_trim_deg", imuRollTrimDeg);
    s.setValue("imu/pitch_trim_deg", imuPitchTrimDeg);
    s.setValue("imu/invert_roll", imuInvertRoll);
    s.setValue("imu/invert_pitch", imuInvertPitch);
    s.setValue("imu/max_correction", imuMaxCorrection);
    s.setValue("llm/export", llmExport);
    s.setValue("llm/allow_torpedo", llmAllowTorpedo);
    s.setValue("llm/allow_arm", llmAllowArm);
    s.setValue("llm/allow_mode", llmAllowMode);
    s.setValue("llm/torpedo_gap_sec", llmTorpedoGapSec);
    for (int i = 0; i < 8; ++i) {
        s.setValue(QString("control/neutral_us_%1").arg(i + 1), motorNeutralUs[i]);
    }
    s.setValue("control/min_us", minUs);
    s.setValue("control/max_us", maxUs);
    for (int i = 0; i < 3; ++i) {
        s.setValue(QString("torpedo/min_us_%1").arg(i + 1), torpedoMinUs[i]);
        s.setValue(QString("torpedo/neutral_us_%1").arg(i + 1), torpedoNeutralUs[i]);
        s.setValue(QString("torpedo/max_us_%1").arg(i + 1), torpedoMaxUs[i]);
    }
}
