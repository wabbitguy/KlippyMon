// =============================================================================
// Translation.h — KlippyMon localisation
// =============================================================================
//
// HOW TO USE
// ----------
// 1. Open Settings.h and uncomment ONE language only:
//
//      #define LANG_EN   // English  (default)
//      #define LANG_FR   // French
//      #define LANG_DE   // German
//      #define LANG_ES   // Spanish
//      #define LANG_NL   // Dutch
//      #define LANG_PT   // Portuguese
//      #define LANG_TR   // Turkish
//      #define LANG_IT   // Italian
//
// 2. Recompile and flash. That's it!
//
// FONT NOTE
// ---------
// strNozzle, strProgress, strBed, strIdle, strPrep and strWifiReset are drawn
// with the built-in Font 2, which has plain ASCII only: write them without
// accents (e.g. "Duese", "Progres"), or the accented letters are left out.
// The other screen texts use NotoSansBold15 (data folder), which has Latin-1
// plus Turkish ğ ı İ ş Ş. The web page text can use any character.
//
// GAUGE HEADING NOTE
// ------------------
// strNozzle, strProgress, strBed must be short — limited pixel width on
// the 240px wide screen. strPrep must be 5 chars or fewer — confined space
// inside the gauge arc.
//
// FPT (Finish Print Time) and ETA are universal — no translation needed.
// KlippyMon stays as-is on the network regardless of language.
// =============================================================================

#ifndef TRANSLATION_H
#define TRANSLATION_H

// -----------------------------------------------------------------------------
// Default to English if nothing is defined
// -----------------------------------------------------------------------------
#if !defined(LANG_EN) && !defined(LANG_FR) && !defined(LANG_DE) && \
    !defined(LANG_ES) && !defined(LANG_NL) && !defined(LANG_PT) && \
    !defined(LANG_TR) && !defined(LANG_IT)
  #define LANG_EN
#endif

// =============================================================================
//  ENGLISH
// =============================================================================
#ifdef LANG_EN

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Nozzle";
const char strProgress[]    = "Progress";
const char strBed[]         = "Bed";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Idle";
const char strPrep[]        = "PREP";


const char strPrintFailed[] = "Print Failed";  // Klipper error
const char strPrintCancelled[] = "Print Cancelled";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Total";
const char strHrs[]         = "hrs";
const char strMins[]        = "mins";

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Stats";
const char strJobs[]        = "Jobs";
const char strCompleted[]   = "Completed";
const char strCancelled[]   = "Cancelled";
const char strPrintTime[]   = "Print Time";
const char strFilament[]    = "Filament";
const char strLongest[]     = "Longest";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Access Point Active";
const char strWifiReset[]  = "WiFi reset in 5 seconds";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Printer Settings";
const char wcSecWifi[]          = "WiFi Control";
const char wcPrinterIP[]        = "Printer IP";
const char wcPrinterPort[]      = "Printer Port";
const char wcClock24[]          = "24 Hour Clock";
const char wcInvert[]           = "Invert colours";
const char wcInvertHint[]       = "Colour inversion correction";
const char wcSaveBtn[]          = "Update &amp; Save";
const char wcWifiResetBtn[]     = "&#x26A0; Reset WiFi";
const char wcWifiResetTitle[]   = "&#x26A0; Reset WiFi?";
const char wcWifiResetBody[]    = "Erases saved WiFi credentials and reboots into setup mode. Reconnect via the KlippyMon hotspot.";
const char wcWifiResetYes[]     = "Yes, reset";
const char wcWifiResetCancel[]  = "Cancel";
const char wcWifiResetting[]    = "Resetting WiFi...";
const char wcWifiResetHotspot[] = "Rebooting. Connect to the <strong>KlippyMon</strong> hotspot.";
const char wcSaved[]            = "&#10003; Settings updated and saved.";  // popup after Update
const char wcOkBtn[]            = "OK";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Push Notifications (ntfy)";
const char wcNtfyEnabled[]      = "Enable ntfy";
const char wcNtfyServer[]       = "Server URL";
const char wcNtfyTopic[]        = "Topic";
const char wcNtfyToken[]        = "Token (optional)";
const char wcNtfyStallMin[]     = "Stall Timeout (minutes)";
const char wcNtfyPort[]         = "Port (Local Host)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Time Zone Override";
const char wcTzReceived[]       = "Received";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Thumbnail Colour";
const char wcThumbLayers[]      = "Fill Thumbnail by Layer";
const char wcThumbLayersHint[]  = "Unprinted layers are dimmed";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Maintenance Due";
const char wcSecMaint[]          = "Maintenance";
const char wcMaintHours[]        = "Service every (print hours)";
const char wcMaintMonths[]       = "Or every (months)";
const char wcMaintOff[]          = "0 = off";
const char wcMaintLast[]         = "Last done";
const char wcMaintSince[]        = "Printed since";
const char wcMaintDueNow[]       = "Due now";
const char wcMaintDoneBtn[]      = "Maintenance Done";
const char wcMaintDoneTitle[]    = "Maintenance done?";
const char wcMaintDoneBody[]     = "Print hours and months start counting again from today.";
const char wcMaintDoneYes[]      = "Yes, done";

#endif // LANG_EN

// =============================================================================
//  FRENCH
// =============================================================================
#ifdef LANG_FR

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Buse";
const char strProgress[]    = "Progres";
const char strBed[]         = "Lit";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Repos";
const char strPrep[]        = "PREP";

const char strPrintFailed[] = "Échec d'impression";  // Klipper error
const char strPrintCancelled[] = "Impression annulée";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Total";
const char strHrs[]         = "hrs";
const char strMins[]        = "mins";

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Statistiques";
const char strJobs[]        = "Travaux";
const char strCompleted[]   = "Terminés";
const char strCancelled[]   = "Annulés";
const char strPrintTime[]   = "Temps d'impr.";
const char strFilament[]    = "Filament";
const char strLongest[]     = "Plus long";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Point d'accès actif";
const char strWifiReset[]  = "Reinit. WiFi dans 5 s";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Paramètres imprimante";
const char wcSecWifi[]          = "Contrôle WiFi";
const char wcPrinterIP[]        = "IP imprimante";
const char wcPrinterPort[]      = "Port imprimante";
const char wcClock24[]          = "Horloge 24h";
const char wcInvert[]           = "Inverser les couleurs";
const char wcInvertHint[]       = "Correction de l'inversion des couleurs";
const char wcSaveBtn[]          = "Enregistrer";
const char wcWifiResetBtn[]     = "&#x26A0; Réinitialiser WiFi";
const char wcWifiResetTitle[]   = "&#x26A0; Réinitialiser WiFi ?";
const char wcWifiResetBody[]    = "Efface les identifiants WiFi et redémarre en mode configuration. Reconnectez-vous via le hotspot KlippyMon.";
const char wcWifiResetYes[]     = "Oui, réinitialiser";
const char wcWifiResetCancel[]  = "Annuler";
const char wcWifiResetting[]    = "Réinitialisation WiFi...";
const char wcWifiResetHotspot[] = "Redémarrage. Connectez-vous au hotspot <strong>KlippyMon</strong>.";
const char wcSaved[]            = "&#10003; Paramètres mis à jour et enregistrés.";  // popup after Update
const char wcOkBtn[]            = "OK";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Notifications push (ntfy)";
const char wcNtfyEnabled[]      = "Activer ntfy";
const char wcNtfyServer[]       = "URL du serveur";
const char wcNtfyTopic[]        = "Sujet";
const char wcNtfyToken[]        = "Jeton (optionnel)";
const char wcNtfyStallMin[]     = "Délai de blocage (minutes)";
const char wcNtfyPort[]         = "Port (Hôte local)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Fuseau horaire manuel";
const char wcTzReceived[]       = "Reçu";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Couleur de la vignette";
const char wcThumbLayers[]      = "Remplir la vignette par couche";
const char wcThumbLayersHint[]  = "Les couches non imprimées sont estompées";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Entretien requis";
const char wcSecMaint[]          = "Entretien";
const char wcMaintHours[]        = "Entretien toutes les (heures d'impression)";
const char wcMaintMonths[]       = "Ou tous les (mois)";
const char wcMaintOff[]          = "0 = désactivé";
const char wcMaintLast[]         = "Dernier entretien";
const char wcMaintSince[]        = "Imprimé depuis";
const char wcMaintDueNow[]       = "À faire";
const char wcMaintDoneBtn[]      = "Entretien fait";
const char wcMaintDoneTitle[]    = "Entretien fait ?";
const char wcMaintDoneBody[]     = "Les heures d'impression et les mois repartent d'aujourd'hui.";
const char wcMaintDoneYes[]      = "Oui, fait";

#endif // LANG_FR

// =============================================================================
//  GERMAN
// =============================================================================
#ifdef LANG_DE

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Duese";
const char strProgress[]    = "Fortsch.";   // Fortschritt truncated
const char strBed[]         = "Bett";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Frei";
const char strPrep[]        = "VOR";        // Vorbereitung

const char strPrintFailed[] = "Druck fehlgeschlagen";  // Klipper error
const char strPrintCancelled[] = "Druck abgebrochen";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Gesamt";
const char strHrs[]         = "Std";        // Stunden
const char strMins[]        = "Min";        // Minuten

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Statistik";
const char strJobs[]        = "Aufträge";
const char strCompleted[]   = "Fertig";
const char strCancelled[]   = "Abgebrochen";
const char strPrintTime[]   = "Druckzeit";
const char strFilament[]    = "Filament";
const char strLongest[]     = "Längster";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Zugangspunkt aktiv";
const char strWifiReset[]  = "WiFi-Reset in 5 Sek.";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Druckereinstellungen";
const char wcSecWifi[]          = "WiFi-Steuerung";
const char wcPrinterIP[]        = "Drucker IP";
const char wcPrinterPort[]      = "Drucker Port";
const char wcClock24[]          = "24-Stunden-Uhr";
const char wcInvert[]           = "Farben invertieren";
const char wcInvertHint[]       = "Korrektur der Farbumkehrung";
const char wcSaveBtn[]          = "Speichern";
const char wcWifiResetBtn[]     = "&#x26A0; WiFi zurücksetzen";
const char wcWifiResetTitle[]   = "&#x26A0; WiFi zurücksetzen?";
const char wcWifiResetBody[]    = "Löscht WLAN-Daten und startet im Konfigurationsmodus neu. Verbinde mit dem KlippyMon Hotspot.";
const char wcWifiResetYes[]     = "Ja, zurücksetzen";
const char wcWifiResetCancel[]  = "Abbrechen";
const char wcWifiResetting[]    = "WiFi wird zurückgesetzt...";
const char wcWifiResetHotspot[] = "Neustart. Verbinde mit dem Hotspot <strong>KlippyMon</strong>.";
const char wcSaved[]            = "&#10003; Einstellungen aktualisiert und gespeichert.";  // popup after Update
const char wcOkBtn[]            = "OK";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Push-Benachrichtigungen (ntfy)";
const char wcNtfyEnabled[]      = "ntfy aktivieren";
const char wcNtfyServer[]       = "Server-URL";
const char wcNtfyTopic[]        = "Thema";
const char wcNtfyToken[]        = "Token (optional)";
const char wcNtfyStallMin[]     = "Stillstandszeit (Minuten)";
const char wcNtfyPort[]         = "Port (Lokaler Host)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Zeitzone manuell";
const char wcTzReceived[]       = "Empfangen";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Vorschaubild-Farbe";
const char wcThumbLayers[]      = "Vorschaubild schichtweise füllen";
const char wcThumbLayersHint[]  = "Ungedruckte Schichten sind abgedunkelt";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Wartung fällig";
const char wcSecMaint[]          = "Wartung";
const char wcMaintHours[]        = "Wartung alle (Druckstunden)";
const char wcMaintMonths[]       = "Oder alle (Monate)";
const char wcMaintOff[]          = "0 = aus";
const char wcMaintLast[]         = "Zuletzt gewartet";
const char wcMaintSince[]        = "Seitdem gedruckt";
const char wcMaintDueNow[]       = "Jetzt fällig";
const char wcMaintDoneBtn[]      = "Wartung erledigt";
const char wcMaintDoneTitle[]    = "Wartung erledigt?";
const char wcMaintDoneBody[]     = "Druckstunden und Monate zählen ab heute neu.";
const char wcMaintDoneYes[]      = "Ja, erledigt";

#endif // LANG_DE

// =============================================================================
//  SPANISH
// =============================================================================
#ifdef LANG_ES

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Boquil.";    // Boquilla truncated
const char strProgress[]    = "Progreso";
const char strBed[]         = "Cama";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Libre";
const char strPrep[]        = "PREP";

const char strPrintFailed[] = "Impresión fallida";  // Klipper error
const char strPrintCancelled[] = "Impresión cancelada";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Total";
const char strHrs[]         = "hrs";
const char strMins[]        = "mins";

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Estadísticas";
const char strJobs[]        = "Trabajos";
const char strCompleted[]   = "Completados";
const char strCancelled[]   = "Cancelados";
const char strPrintTime[]   = "Tiempo";
const char strFilament[]    = "Filamento";
const char strLongest[]     = "Más largo";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Punto de acceso activo";
const char strWifiReset[]  = "Reinicio WiFi en 5 s";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Configuración impresora";
const char wcSecWifi[]          = "Control WiFi";
const char wcPrinterIP[]        = "IP impresora";
const char wcPrinterPort[]      = "Puerto impresora";
const char wcClock24[]          = "Reloj de 24 horas";
const char wcInvert[]           = "Invertir colores";
const char wcInvertHint[]       = "Corrección de inversión de color";
const char wcSaveBtn[]          = "Guardar";
const char wcWifiResetBtn[]     = "&#x26A0; Restablecer WiFi";
const char wcWifiResetTitle[]   = "&#x26A0; Restablecer WiFi?";
const char wcWifiResetBody[]    = "Borra las credenciales WiFi y reinicia en modo configuración. Reconéctese al hotspot KlippyMon.";
const char wcWifiResetYes[]     = "Sí, restablecer";
const char wcWifiResetCancel[]  = "Cancelar";
const char wcWifiResetting[]    = "Restableciendo WiFi...";
const char wcWifiResetHotspot[] = "Reiniciando. Conéctese al hotspot <strong>KlippyMon</strong>.";
const char wcSaved[]            = "&#10003; Configuración actualizada y guardada.";  // popup after Update
const char wcOkBtn[]            = "Aceptar";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Notificaciones push (ntfy)";
const char wcNtfyEnabled[]      = "Activar ntfy";
const char wcNtfyServer[]       = "URL del servidor";
const char wcNtfyTopic[]        = "Tema";
const char wcNtfyToken[]        = "Token (opcional)";
const char wcNtfyStallMin[]     = "Tiempo de espera (minutos)";
const char wcNtfyPort[]         = "Puerto (Host local)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Zona horaria manual";
const char wcTzReceived[]       = "Recibido";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Color de la miniatura";
const char wcThumbLayers[]      = "Rellenar miniatura por capa";
const char wcThumbLayersHint[]  = "Las capas sin imprimir se ven atenuadas";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Toca mantenimiento";
const char wcSecMaint[]          = "Mantenimiento";
const char wcMaintHours[]        = "Mantenimiento cada (horas de impresión)";
const char wcMaintMonths[]       = "O cada (meses)";
const char wcMaintOff[]          = "0 = desactivado";
const char wcMaintLast[]         = "Último mantenimiento";
const char wcMaintSince[]        = "Impreso desde entonces";
const char wcMaintDueNow[]       = "Toca ahora";
const char wcMaintDoneBtn[]      = "Mantenimiento hecho";
const char wcMaintDoneTitle[]    = "¿Mantenimiento hecho?";
const char wcMaintDoneBody[]     = "Las horas de impresión y los meses vuelven a contar desde hoy.";
const char wcMaintDoneYes[]      = "Sí, hecho";

#endif // LANG_ES

// =============================================================================
//  DUTCH
// =============================================================================
#ifdef LANG_NL

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Nozzle";
const char strProgress[]    = "Voortg.";    // Voortgang truncated
const char strBed[]         = "Bed";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Vrij";
const char strPrep[]        = "PREP";

const char strPrintFailed[] = "Afdruk mislukt";  // Klipper error
const char strPrintCancelled[] = "Afdruk geannuleerd";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Totaal";
const char strHrs[]         = "uur";
const char strMins[]        = "min";

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Statistieken";
const char strJobs[]        = "Opdrachten";
const char strCompleted[]   = "Voltooid";
const char strCancelled[]   = "Geannuleerd";
const char strPrintTime[]   = "Printtijd";
const char strFilament[]    = "Filament";
const char strLongest[]     = "Langste";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Toegangspunt actief";
const char strWifiReset[]  = "WiFi-reset over 5 sec.";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Printerinstellingen";
const char wcSecWifi[]          = "WiFi-beheer";
const char wcPrinterIP[]        = "Printer IP";
const char wcPrinterPort[]      = "Printer poort";
const char wcClock24[]          = "24-uursklok";
const char wcInvert[]           = "Kleuren omkeren";
const char wcInvertHint[]       = "Correctie voor kleurinversie";
const char wcSaveBtn[]          = "Opslaan";
const char wcWifiResetBtn[]     = "&#x26A0; WiFi resetten";
const char wcWifiResetTitle[]   = "&#x26A0; WiFi resetten?";
const char wcWifiResetBody[]    = "Verwijdert WiFi-gegevens en herstart in configuratiemodus. Verbind opnieuw via de KlippyMon hotspot.";
const char wcWifiResetYes[]     = "Ja, resetten";
const char wcWifiResetCancel[]  = "Annuleren";
const char wcWifiResetting[]    = "WiFi wordt gereset...";
const char wcWifiResetHotspot[] = "Herstarten. Verbind met het <strong>KlippyMon</strong> hotspot.";
const char wcSaved[]            = "&#10003; Instellingen bijgewerkt en opgeslagen.";  // popup after Update
const char wcOkBtn[]            = "OK";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Pushmeldingen (ntfy)";
const char wcNtfyEnabled[]      = "ntfy inschakelen";
const char wcNtfyServer[]       = "Server URL";
const char wcNtfyTopic[]        = "Onderwerp";
const char wcNtfyToken[]        = "Token (optioneel)";
const char wcNtfyStallMin[]     = "Wachttijd (minuten)";
const char wcNtfyPort[]         = "Poort (Lokale host)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Tijdzone handmatig";
const char wcTzReceived[]       = "Ontvangen";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Kleur miniatuur";
const char wcThumbLayers[]      = "Miniatuur per laag vullen";
const char wcThumbLayersHint[]  = "Niet geprinte lagen zijn gedimd";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Onderhoud nodig";
const char wcSecMaint[]          = "Onderhoud";
const char wcMaintHours[]        = "Onderhoud elke (printuren)";
const char wcMaintMonths[]       = "Of elke (maanden)";
const char wcMaintOff[]          = "0 = uit";
const char wcMaintLast[]         = "Laatst gedaan";
const char wcMaintSince[]        = "Sindsdien geprint";
const char wcMaintDueNow[]       = "Nu nodig";
const char wcMaintDoneBtn[]      = "Onderhoud gedaan";
const char wcMaintDoneTitle[]    = "Onderhoud gedaan?";
const char wcMaintDoneBody[]     = "Printuren en maanden tellen vanaf vandaag opnieuw.";
const char wcMaintDoneYes[]      = "Ja, gedaan";

#endif // LANG_NL

// =============================================================================
//  PORTUGUESE
// =============================================================================
#ifdef LANG_PT

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Bocal";
const char strProgress[]    = "Progresso";
const char strBed[]         = "Cama";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Livre";
const char strPrep[]        = "PREP";

const char strPrintFailed[] = "Impressão falhou";  // Klipper error
const char strPrintCancelled[] = "Impressão cancelada";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Total";
const char strHrs[]         = "hrs";
const char strMins[]        = "mins";

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Estatísticas";
const char strJobs[]        = "Trabalhos";
const char strCompleted[]   = "Concluídos";
const char strCancelled[]   = "Cancelados";
const char strPrintTime[]   = "Tempo";
const char strFilament[]    = "Filamento";
const char strLongest[]     = "Mais longo";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Ponto de acesso ativo";
const char strWifiReset[]  = "Reinicio WiFi em 5 s";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Configurações da impressora";
const char wcSecWifi[]          = "Controle WiFi";
const char wcPrinterIP[]        = "IP da impressora";
const char wcPrinterPort[]      = "Porta da impressora";
const char wcClock24[]          = "Relógio 24h";
const char wcInvert[]           = "Inverter cores";
const char wcInvertHint[]       = "Correção de inversão de cores";
const char wcSaveBtn[]          = "Salvar";
const char wcWifiResetBtn[]     = "&#x26A0; Redefinir WiFi";
const char wcWifiResetTitle[]   = "&#x26A0; Redefinir WiFi?";
const char wcWifiResetBody[]    = "Apaga credenciais WiFi e reinicia no modo configuração. Reconecte-se ao hotspot KlippyMon.";
const char wcWifiResetYes[]     = "Sim, redefinir";
const char wcWifiResetCancel[]  = "Cancelar";
const char wcWifiResetting[]    = "Redefinindo WiFi...";
const char wcWifiResetHotspot[] = "Reiniciando. Conecte-se ao hotspot <strong>KlippyMon</strong>.";
const char wcSaved[]            = "&#10003; Configurações atualizadas e salvas.";  // popup after Update
const char wcOkBtn[]            = "OK";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Notificações push (ntfy)";
const char wcNtfyEnabled[]      = "Ativar ntfy";
const char wcNtfyServer[]       = "URL do servidor";
const char wcNtfyTopic[]        = "Tópico";
const char wcNtfyToken[]        = "Token (opcional)";
const char wcNtfyStallMin[]     = "Tempo de espera (minutos)";
const char wcNtfyPort[]         = "Porta (Host local)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Fuso horário manual";
const char wcTzReceived[]       = "Recebido";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Cor da miniatura";
const char wcThumbLayers[]      = "Preencher miniatura por camada";
const char wcThumbLayersHint[]  = "Camadas não impressas ficam escurecidas";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Manutenção devida";
const char wcSecMaint[]          = "Manutenção";
const char wcMaintHours[]        = "Manutenção a cada (horas de impressão)";
const char wcMaintMonths[]       = "Ou a cada (meses)";
const char wcMaintOff[]          = "0 = desligado";
const char wcMaintLast[]         = "Última manutenção";
const char wcMaintSince[]        = "Impresso desde então";
const char wcMaintDueNow[]       = "Já devida";
const char wcMaintDoneBtn[]      = "Manutenção feita";
const char wcMaintDoneTitle[]    = "Manutenção feita?";
const char wcMaintDoneBody[]     = "As horas de impressão e os meses voltam a contar a partir de hoje.";
const char wcMaintDoneYes[]      = "Sim, feita";

#endif // LANG_PT

// =============================================================================
//  TURKISH
// =============================================================================
#ifdef LANG_TR

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Nozul";
const char strProgress[]    = "Ilerleme";
const char strBed[]         = "Tabla";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Bosta";
const char strPrep[]        = "HAZR";       // Hazırlık

const char strPrintFailed[] = "Baski Basarisiz";  // Klipper error
const char strPrintCancelled[] = "Baski Iptal";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Toplam";
const char strHrs[]         = "saat";
const char strMins[]        = "dak";        // dakika

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "İstatistik";
const char strJobs[]        = "İşler";
const char strCompleted[]   = "Tamamlanan";
const char strCancelled[]   = "İptal";
const char strPrintTime[]   = "Baskı Süresi";
const char strFilament[]    = "Filament";
const char strLongest[]     = "En Uzun";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Erişim noktası aktif";
const char strWifiReset[]  = "WiFi 5 sn icinde sifirlanir";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Yazıcı Ayarları";
const char wcSecWifi[]          = "WiFi Kontrolü";
const char wcPrinterIP[]        = "Yazıcı IP";
const char wcPrinterPort[]      = "Yazıcı Portu";
const char wcClock24[]          = "24 saat formatı";
const char wcInvert[]           = "Renkleri ters çevir";
const char wcInvertHint[]       = "Renk ters çevirme düzeltmesi";
const char wcSaveBtn[]          = "Kaydet";
const char wcWifiResetBtn[]     = "&#x26A0; WiFi Sıfırla";
const char wcWifiResetTitle[]   = "&#x26A0; WiFi Sıfırla?";
const char wcWifiResetBody[]    = "WiFi bilgilerini siler ve yapılandırma modunda yeniden başlatır. KlippyMon hotspotuna bağlanın.";
const char wcWifiResetYes[]     = "Evet, sıfırla";
const char wcWifiResetCancel[]  = "İptal";
const char wcWifiResetting[]    = "WiFi sıfırlanıyor...";
const char wcWifiResetHotspot[] = "Yeniden başlatılıyor. <strong>KlippyMon</strong> hotspotuna bağlanın.";
const char wcSaved[]            = "&#10003; Ayarlar güncellendi ve kaydedildi.";  // popup after Update
const char wcOkBtn[]            = "Tamam";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Anlık Bildirimler (ntfy)";
const char wcNtfyEnabled[]      = "ntfy'yi etkinleştir";
const char wcNtfyServer[]       = "Sunucu URL";
const char wcNtfyTopic[]        = "Konu";
const char wcNtfyToken[]        = "Token (isteğe bağlı)";
const char wcNtfyStallMin[]     = "Bekleme süresi (dakika)";
const char wcNtfyPort[]         = "Port (Yerel host)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Saat dilimi elle";
const char wcTzReceived[]       = "Alınan";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Küçük resim rengi";
const char wcThumbLayers[]      = "Küçük resmi katmana göre doldur";
const char wcThumbLayersHint[]  = "Basılmamış katmanlar soluk görünür";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Bakım zamanı";
const char wcSecMaint[]          = "Bakım";
const char wcMaintHours[]        = "Bakım aralığı (baskı saati)";
const char wcMaintMonths[]       = "Veya her (ay)";
const char wcMaintOff[]          = "0 = kapalı";
const char wcMaintLast[]         = "Son bakım";
const char wcMaintSince[]        = "O zamandan beri baskı";
const char wcMaintDueNow[]       = "Şimdi gerekli";
const char wcMaintDoneBtn[]      = "Bakım yapıldı";
const char wcMaintDoneTitle[]    = "Bakım yapıldı mı?";
const char wcMaintDoneBody[]     = "Baskı saatleri ve aylar bugünden itibaren yeniden sayılır.";
const char wcMaintDoneYes[]      = "Evet, yapıldı";

#endif // LANG_TR

// =============================================================================
//  ITALIAN
// =============================================================================
#ifdef LANG_IT

// ── Gauge headings ────────────────────────────────────────────────────────
const char strNozzle[]      = "Ugello";
const char strProgress[]    = "Progresso";
const char strBed[]         = "Piatto";

// ── Progress gauge centre (max 5 chars) ──────────────────────────────────
const char strIdle[]        = "Fermo";
const char strPrep[]        = "PREP";       // Preparazione

const char strPrintFailed[] = "Stampa fallita";  // Klipper error
const char strPrintCancelled[] = "Stampa annullata";

// ── Success screen ────────────────────────────────────────────────────────
const char strTotal[]       = "Totale";
const char strHrs[]         = "ore";
const char strMins[]        = "min";

// ── Stats screen (tap) ────────────────────────────────────────────────────
const char strStats[]       = "Statistiche";
const char strJobs[]        = "Lavori";
const char strCompleted[]   = "Completati";
const char strCancelled[]   = "Annullati";
const char strPrintTime[]   = "Tempo";
const char strFilament[]    = "Filamento";
const char strLongest[]     = "Più lungo";

// ── WiFi screens ──────────────────────────────────────────────────────────
const char strAPActive[]   = "Access point attivo";
const char strWifiReset[]  = "Reset WiFi tra 5 secondi";

// ── Web UI ────────────────────────────────────────────────────────────────
const char wcTitle[]            = "KlippyMon";
const char wcSecPrinter[]       = "Impostazioni stampante";
const char wcSecWifi[]          = "Controllo WiFi";
const char wcPrinterIP[]        = "IP stampante";
const char wcPrinterPort[]      = "Porta stampante";
const char wcClock24[]          = "Orologio 24 ore";
const char wcInvert[]           = "Inverti colori";
const char wcInvertHint[]       = "Correzione dell'inversione dei colori";
const char wcSaveBtn[]          = "Aggiorna e salva";
const char wcWifiResetBtn[]     = "&#x26A0; Reset WiFi";
const char wcWifiResetTitle[]   = "&#x26A0; Reset WiFi?";
const char wcWifiResetBody[]    = "Cancella le credenziali WiFi salvate e riavvia in modalità configurazione. Riconnettiti tramite l'hotspot KlippyMon.";
const char wcWifiResetYes[]     = "Sì, resetta";
const char wcWifiResetCancel[]  = "Annulla";
const char wcWifiResetting[]    = "Reset WiFi in corso...";
const char wcWifiResetHotspot[] = "Riavvio in corso. Connettiti all'hotspot <strong>KlippyMon</strong>.";
const char wcSaved[]            = "&#10003; Impostazioni aggiornate e salvate.";  // popup after Update
const char wcOkBtn[]            = "OK";  // closes that popup

// ── ntfy Notifications (Web UI) ──────────────────────────────────────────
const char wcSecNtfy[]          = "Notifiche push (ntfy)";
const char wcNtfyEnabled[]      = "Abilita ntfy";
const char wcNtfyServer[]       = "URL del server";
const char wcNtfyTopic[]        = "Topic";
const char wcNtfyToken[]        = "Token (facoltativo)";
const char wcNtfyStallMin[]     = "Timeout stallo (minuti)";
const char wcNtfyPort[]         = "Porta (host locale)";

// ── Time zone (Web UI) ───────────────────────────────────────────────────
const char wcTzOverride[]       = "Fuso orario manuale";
const char wcTzReceived[]       = "Ricevuto";  // as in "Received: UTC−8"

// ── Thumbnail colour (Web UI) ────────────────────────────────────────────
const char wcThumbColour[]      = "Colore miniatura";
const char wcThumbLayers[]      = "Riempi miniatura per strato";
const char wcThumbLayersHint[]  = "Gli strati non stampati sono attenuati";

// ── Maintenance ──────────────────────────────────────────────────────────
const char strMaintDue[]         = "Manutenzione dovuta";
const char wcSecMaint[]          = "Manutenzione";
const char wcMaintHours[]        = "Manutenzione ogni (ore di stampa)";
const char wcMaintMonths[]       = "Oppure ogni (mesi)";
const char wcMaintOff[]          = "0 = disattivato";
const char wcMaintLast[]         = "Ultima manutenzione";
const char wcMaintSince[]        = "Stampato da allora";
const char wcMaintDueNow[]       = "Da fare ora";
const char wcMaintDoneBtn[]      = "Manutenzione fatta";
const char wcMaintDoneTitle[]    = "Manutenzione fatta?";
const char wcMaintDoneBody[]     = "Le ore di stampa e i mesi ripartono da oggi.";
const char wcMaintDoneYes[]      = "Sì, fatta";

#endif // LANG_IT

#endif // TRANSLATION_H
