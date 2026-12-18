// Served to administrators only, together with its dictionary and styles.
import { t } from "../assets/js/i18n.js";
import { startShell } from "../assets/js/shell.js";

const user = await startShell(["/admin-assets/i18n"]);
const greet = () => {
  document.getElementById("greeting").textContent = t("admin.greeting", { name: user.displayName });
};
document.addEventListener("localechange", greet);
greet();
