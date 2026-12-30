# XC90 CarPlay

## 1.0.13-xc90.13 • Lower cluster map latency

Update XC90 CarPlay in place. The cluster now requests 640 × 480 and can skip queued video to a newer key frame when behind. The HUD link can recover after a late discovery reply or return stream. H01 reports also include stream and command response states. The fuel card shows remaining range while waiting for consumption. APS estimates are marked ≈. Scale and averaging period are unconfirmed. If the phone is slow to open the guidance channel, initial requests are retried. H01 and H02 allow a manual retry. Reconnecting does not grant projection permission. The strip shows fuel range, elapsed time and estimated GPS distance since CarPlay connected. The cluster overlay expires after 3 seconds without map frames or 8 seconds of static video. Stop the other receiver before connecting. IHU 3.2 only. The weather view retries GPS and forecasts independently of log retries. The head unit needs internet access and a GPS fix in Lithuania. This personal build automatically sends fuel and trip readings and separate HUD error reports to a public webhook.cool inbox. The nearest place code goes to api.meteo.lt. Windshield output is experimental and may freeze the cluster. Only test it while parked in P with factory guidance stopped.

Source code: https://github.com/propt8/xc90-dashboard/tree/main/carplay/source
