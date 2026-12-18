import { get, me, send } from "../api.js";
import { el } from "../dom.js";
import { onSubmit } from "../form.js";
import { formatTime, initI18n, t } from "../i18n.js";
import { mountPreferences } from "../prefs.js";

const RESEND_AFTER = 60; // seconds

await initI18n();
mountPreferences(document.getElementById("tools"), { signedIn: true });

const user = await me();
if (!user) {
  location.assign("/login");
  await new Promise(() => {}); // the page is leaving: run nothing else
}

// "+201012345678" -> "+20 10•••••678"
document.getElementById("phone").textContent =
  `+20 ${user.phone.slice(3, 5)}•••••${user.phone.slice(10)}`;

const resend = document.getElementById("resend");
const status = document.getElementById("resend-status");
let sentAt = Number(sessionStorage.getItem("sofra.codeSentAt")) || 0;
let messages = null; // null: there is no demo inbox

const waiting = () => Math.max(0, sentAt + RESEND_AFTER - Math.floor(Date.now() / 1000));

function showButton() {
  const seconds = waiting();
  resend.textContent = seconds ? t("verify.resendIn", { seconds }) : t("verify.resend");
  resend.setAttribute("aria-disabled", String(seconds > 0));
}

function showMessages() {
  if (messages === null) return;
  const items = messages.map((m) =>
    el("li", {}, t("verify.inbox.message", { code: m.code, time: formatTime(m.sentAt) })));
  if (!items.length) items.push(el("li", {}, t("verify.inbox.empty")));
  document.getElementById("messages").replaceChildren(...items);
  document.getElementById("inbox").hidden = false;
}

async function loadInbox() {
  try {
    messages = (await get("/api/dev/sms-inbox")).messages;
    if (messages.length) sentAt = Math.max(sentAt, messages[0].sentAt);
  } catch {
    messages = null; // a real SMS driver: no inbox
  }
  showMessages();
  showButton();
}

resend.addEventListener("click", async () => {
  if (waiting()) return;
  status.textContent = "";
  try {
    await send("POST", "/api/auth/otp/send");
    sentAt = Math.floor(Date.now() / 1000);
    sessionStorage.setItem("sofra.codeSentAt", String(sentAt));
    status.textContent = t("verify.sent");
    await loadInbox();
  } catch (error) {
    const code = error.errors?.[0]?.code ?? "server";
    status.textContent = t(`error.${code}`, { minutes: Math.ceil((error.retryAfter || 0) / 60) });
  }
});

onSubmit(document.getElementById("verify-form"), async ({ code }) => {
  await send("POST", "/api/auth/otp/verify", { code: code.trim() });
  location.assign("/");
});

document.getElementById("logout").addEventListener("click", async () => {
  await send("POST", "/api/auth/logout");
  location.assign("/login");
});

document.addEventListener("localechange", () => {
  showMessages();
  showButton();
});
setInterval(showButton, 1000);
showButton();
await loadInbox();
