#!/usr/bin/env python3
"""Round27 shell audit regression test (host only, no IPA).

Locks the proven shell UI/settings/launch/icon/entitlements/bundle
facts: plist shape + version still 0.90 (bump is final-step only),
icon 1024 RGB no-alpha, launch color black, entitlements exactly
increased-memory wired to full targets only, design docs excluded
from every bundle target, overlay perf guards present in source.
"""
import json, plistlib, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
fails = []
def chk(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond: fails.append(name)

info = plistlib.loads((R/"src/ios/Info.plist").read_bytes())
chk("version still 0.90/90 (final-step bump)", info["CFBundleShortVersionString"]=="0.90" and info["CFBundleVersion"]=="90")
chk("fullscreen", info.get("UIRequiresFullScreen") is True)
chk("landscape only", set(info["UISupportedInterfaceOrientations"])==
    {"UIInterfaceOrientationLandscapeLeft","UIInterfaceOrientationLandscapeRight"})
chk("metal+arm64 caps", set(info["UIRequiredDeviceCapabilities"])=={"metal","arm64"})
chk("launch screen color named", info["UILaunchScreen"]["UIColorName"]=="LaunchBackground")
chk("file sharing (Documents staging)", info["UIFileSharingEnabled"] is True)
chk("icon name", info["CFBundleIconName"]=="AppIcon")

lc = json.loads((R/"src/ios/Assets.xcassets/LaunchBackground.colorset/Contents.json").read_text())
comp = lc["colors"][0]["color"]["components"]
chk("launch color black (matches view/letterbox)",
    comp=={"alpha":"1.000","blue":"0.000","green":"0.000","red":"0.000"})

png = (R/"src/ios/Assets.xcassets/AppIcon.appiconset/AppIcon1024.png").read_bytes()
w,h,bd,ct = struct.unpack(">IIBB", png[16:26])
chk("icon 1024x1024 RGB no-alpha", (w,h,bd,ct)==(1024,1024,8,2))
ic = json.loads((R/"src/ios/Assets.xcassets/AppIcon.appiconset/Contents.json").read_text())
chk("icon single-size universal", ic["images"]==[{"filename":"AppIcon1024.png","idiom":"universal","platform":"ios","size":"1024x1024"}])

ent = plistlib.loads((R/"src/ios/TheGoodPirate.entitlements").read_bytes())
chk("entitlements exactly increased-memory",
    ent=={"com.apple.developer.kernel.increased-memory-limit": True})

proj = (R/"project.yml").read_text()
chk("md excluded x6 (ios+runtime, 3 targets)", proj.count('- "*.md"')==6)
chk("entitlements wired full x2, not shell",
    proj.count("CODE_SIGN_ENTITLEMENTS: src/ios/TheGoodPirate.entitlements")==2)
chk("shell bundle id distinct", "local.hamza.thegoodpirate\n" in proj)

vc = (R/"src/ios/AC4ViewController.mm").read_text()
for name, s in [("heartbeat async", "AC4StageHeartbeat(hb)"),
                ("perf line only when visible", "if(showPerf)_perfLabel.text"),
                ("drawable equality guard", "CGSizeEqualToSize(self.metalLayer.drawableSize,want)"),
                ("progress percent coalesce", "pct==lastPct"),
                ("perf overlay toggle UI", "Hide perf overlay"),
                ("popover anchor rect", "sourceRect=_gear.frame"),
                ("stick cached", "UIView *stick=_stickView"),
                ("no per-tick z-order", vc.count("[self.view bringSubviewToFront")==3)]:
    chk(name, s if isinstance(s,bool) else s in vc)
log = (R/"src/ios/AC4Log.m").read_text()
chk("heartbeat coalesce+gen guard", "g_hb_pending" in log and "gen==g_stage_gen" in log)
chk("stamp serialized", "ac4_stamp_now" in log and log.count("stringFromDate")==2)
setm = (R/"src/ios/AC4Settings.m").read_text()
chk("applyPreset range clamp", "p>AC4PresetCustom)p=AC4PresetAuto" in setm)
chk("window black", "backgroundColor=UIColor.blackColor" in (R/"src/ios/AppDelegate.m").read_text())

print(f"shell27_audit_test: {'FAIL '+str(fails) if fails else 'PASS all'}")
sys.exit(1 if fails else 0)
