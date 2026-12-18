import { t } from "../i18n.js";
import { startShell } from "../shell.js";

const user = await startShell();
const heading = () => {
  document.getElementById("pending-title").textContent =
    t("charity.pending.heading", { name: user.displayName });
};
document.addEventListener("localechange", heading);
heading();
