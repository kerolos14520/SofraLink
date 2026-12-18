// Same-origin JSON requests with the session cookie and CSRF token.
let csrfToken = null;

export class ApiError extends Error {
  constructor(status, errors, retryAfter = 0) {
    super(`API error ${status}`);
    this.status = status;
    this.errors = errors;
    this.retryAfter = retryAfter;
  }
}

async function request(method, path, body) {
  const headers = {};
  if (body !== undefined) headers["Content-Type"] = "application/json";
  if (method !== "GET" && csrfToken) headers["X-CSRF-Token"] = csrfToken;

  let response;
  let payload;
  try {
    response = await fetch(path, {
      method,
      headers,
      body: body === undefined ? undefined : JSON.stringify(body),
      credentials: "same-origin",
    });
    payload = await response.json();
  } catch {
    throw new ApiError(0, [{ code: response ? "server" : "network" }]);
  }
  if (!response.ok) {
    throw new ApiError(response.status, payload.errors ?? [{ code: "server" }],
      Number(response.headers.get("Retry-After")) || 0);
  }
  if (payload.data?.csrfToken) csrfToken = payload.data.csrfToken;
  return payload.data;
}

export const get = (path) => request("GET", path);

// The current user (or null); also obtains the CSRF token.
export async function me() {
  return (await request("GET", "/api/auth/me")).user;
}

export async function send(method, path, body = {}) {
  if (!csrfToken) await me();
  try {
    return await request(method, path, body);
  } catch (error) {
    // The session expired while the page was open: get a new token and try once more.
    if (error.status === 403 && error.errors[0]?.code === "csrf") {
      await me();
      return request(method, path, body);
    }
    throw error;
  }
}
