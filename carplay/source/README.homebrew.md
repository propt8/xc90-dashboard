# XC90 CarPlay

## 1.0.13-xc90.15 • Auto HUD discovery retry and blank windshield reporting

Update XC90 CarPlay in place. IHU 3.2 only. Stop the other receiver before connecting. The strip shows distance since connection (GPS), fuel range and elapsed time. Tap it for details. APS consumption values marked ≈ are estimates. The weather dashboard and second map stream are disabled.

With navigation open while parked, tap the strip and choose Kopijuoti į skydelį to copy the upper part of CarPlay to the cluster. Other apps or notifications may also appear. Touching the CarPlay picture stops copying. This has only been tested on a computer. Windshield HUD is separate, experimental and may freeze the cluster. Only test it in P with factory guidance stopped.

Tap the HUD report button in trip details to report a blank windshield, including after a delivery failure. Auto HUD retries silent discovery once and reports prolonged initial waiting.

This personal build automatically sends fuel and trip readings and separate HUD error reports to a public webhook.cool inbox.

Source code: https://github.com/propt8/xc90-dashboard/tree/main/carplay/source
