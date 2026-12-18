import { initI18n } from "../i18n.js";
import { mountPreferences } from "../prefs.js";

await initI18n();
mountPreferences(document.getElementById("tools"));
