# Review request for MarkusE (draft, not submitted)

Hallo Markus,

bei der Untersuchung von OSD-Hängern ist mir aufgefallen, dass TVScraper
die persistente SQLite-Sicherung über dieselbe FULLMUTEX-Verbindung wie
die Serviceabfragen ausführt. Der bisherige Backup-Aufruf kopiert alle
Seiten in einem Schritt. Das kann die Verbindung während des Schreibens
auf die Festplatte für andere Threads blockieren.

Der vorgeschlagene Patch öffnet die vorhandene RAM-Datenbank für die
Sicherung über eine eigene Read-only-Verbindung und kopiert in
128-Seiten-Schritten. Zwischen den Schritten kann SQLite die Quellsperre
freigeben. Die Wiederherstellung beim Start bleibt unverändert. Kein
neuer Thread, keine Schema- oder Service-API-Änderung.

Auf meinem yaVDR (VDR 2.8.4, TVScraper 1.2.16, ca. 212 MiB DB) hatte ich
zuvor einen Serviceaufruf von 5,45 s gemessen. Mit der instrumentierten
Variante wurden in knapp acht Stunden sieben Backups mit SQLITE_DONE
protokolliert, ohne Busy-Retries oder erneute kritische OSD-Blockierung.
Die ersten fünf Sicherungen erfolgten noch mit unverändertem OSD-Plugin.
Der längste protokollierte TVScraper-Serviceaufruf im OSD betrug 58 ms.
Das sind Beobachtungen, kein kontrollierter A/B-Test; die genaue Ursache
des ursprünglichen Hängers ist damit noch nicht bewiesen.

Der Patch ist klein gehalten. Die Schrittgröße und kurzen Pausen sind
zunächst empirische Parameter. Mich würde interessieren, ob du den
Ansatz grundsätzlich für sinnvoll hältst.

Viele Grüße
Holger
