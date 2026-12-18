// What every signed-in page shares: translations, preferences, logout and the current user.
import { me, send } from "./api.js";
import { initI18n } from "./i18n.js";
import { mountPreferences } from "./prefs.js";

export async function startShell(dictionaries = []) {
  await initI18n(dictionaries);
  const tools = document.getElementById("tools");
  const logout = document.getElementById("logout");
  mountPreferences(tools, { signedIn: true });
  tools.append(logout); // keep sign out last
  logout.addEventListener("click", async () => {
    await send("POST", "/api/auth/logout");
    location.assign("/login");
  });

  const user = await me();
  if (!user) {
    location.assign("/login");
    return new Promise(() => {}); // the page is leaving: run nothing else
  }
  return user;
}
