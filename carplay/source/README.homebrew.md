# XC90 CarPlay

## 1.0.13-xc90.18 • Driver display choices

Update XC90 CarPlay in place. IHU 3.2 only. Stop the other receiver before connecting. The strip shows distance since connection (GPS), fuel range and elapsed time. Tap it for details. APS consumption values marked ≈ are estimates. The weather dashboard remains off.

To test the windshield without a phone, park in P, stop factory guidance, disconnect the iPhone and enable the car's HUD. In Settings → General choose Testuoti HUD and confirm. The app starts the wired receiver if needed and requests one right arrow at 100 m for three seconds. It cannot verify the gear, motion or actual projection. Stop with Stabdyti. A stuck arrow or cluster is possible. Check both displays before moving. Use the report button if the test arrow did not appear.

Settings → Driver display applies on the next connection. The default Iš centro keeps a single stream. Posūkiai requests a separate turn card from the iPhone. Use 640 × 480 for the largest text. Some navigation apps may show a map instead. Slėpti skydelyje hides the phone stream for this session.

Includes selected video, audio, reconnect and startup fixes through SensusCarPlay 1.0.19-beta. For the optional live home tile, stop the receiver and open Settings → General. Wireless remains experimental.

While parked with the turn card at top left, tap the strip and choose Posūkis skydelyje. The driver display enlarges this card. Other layouts or overlays can give missing or incorrect results. Touching the CarPlay picture stops copying. This has only been tested on a computer. Windshield HUD is separate, experimental and may freeze the cluster. Only test it in P with factory guidance stopped.

Tap the HUD report button in trip details to report a blank windshield, including after a delivery failure. Auto HUD retries silent discovery once and reports prolonged initial waiting.

This personal build automatically sends fuel and trip readings and separate HUD error reports to a public webhook.cool inbox.

Source code: https://github.com/propt8/xc90-dashboard/tree/main/carplay/source
