import { t } from "../i18n.js";
import { startShell } from "../shell.js";

const user = await startShell();
const greet = () => {
  document.getElementById("greeting").textContent = t("donor.greeting", { name: user.displayName });
};
document.addEventListener("localechange", greet);
greet();

const status = document.getElementById("donate-status");
document.getElementById("donate").addEventListener("click", () => {
  status.dataset.i18n = "donor.soon";
  status.textContent = t("donor.soon");
});
