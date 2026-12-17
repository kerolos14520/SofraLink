/* SofraLink frontend - the ONLY file that talks to the C++ API (all fetch calls live here),
 * plus a few small DOM helpers (SofraUi) shared by every page.
 * Business rules (validation, status workflow, matching) stay on the C++ server. */
(function (global) {
  'use strict';

  // Same origin when served by the C++ server on :8080; otherwise (file://, Live Server...)
  // talk to http://localhost:8080 (the server allows CORS). Override with window.SOFRALINK_API_BASE.
  const API_BASE =
    typeof global.SOFRALINK_API_BASE === 'string'
      ? global.SOFRALINK_API_BASE
      : global.location && global.location.port === '8080'
        ? ''
        : 'http://localhost:8080';

  class ApiError extends Error {
    constructor(message, status, errors, code) {
      super(message);
      this.name = 'ApiError';
      this.status = status;
      this.code = code || '';
      this.errors = errors && errors.length ? errors : [message];
    }
  }

  async function request(method, path, body) {
    const options = { method, headers: {} };
    if (method === 'POST' || method === 'PUT') {
      options.headers['Content-Type'] = 'application/json';
      options.body = JSON.stringify(body === undefined ? {} : body); // POST must always carry a body
    }
    let response;
    try {
      response = await fetch(API_BASE + path, options);
    } catch (networkError) {
      throw new ApiError('Cannot reach the SofraLink server.', 0, null, 'network');
    }
    let payload = null;
    try {
      payload = await response.json();
    } catch (parseError) {
      /* handled below */
    }
    if (!payload) {
      throw new ApiError('The server sent an unexpected response (HTTP ' + response.status + ').', response.status, null, 'unexpected');
    }
    if (!response.ok || payload.success === false) {
      throw new ApiError(payload.message || 'Request failed (HTTP ' + response.status + ').', response.status, payload.errors);
    }
    return payload.data;
  }

  const SofraApi = {
    ApiError,
    baseUrl: API_BASE,
    health: () => request('GET', '/api/health'),

    listDonations: () => request('GET', '/api/donations'),
    getDonation: (id) => request('GET', '/api/donations/' + encodeURIComponent(id)),
    createDonation: (donation) => request('POST', '/api/donations', donation),
    updateDonation: (id, changes) => request('PUT', '/api/donations/' + encodeURIComponent(id), changes),
    cancelDonation: (id) => request('POST', '/api/donations/' + encodeURIComponent(id) + '/cancel'),

    listRequests: () => request('GET', '/api/requests'),
    getRequest: (id) => request('GET', '/api/requests/' + encodeURIComponent(id)),
    createRequest: (foodRequest) => request('POST', '/api/requests', foodRequest),
    updateRequest: (id, changes) => request('PUT', '/api/requests/' + encodeURIComponent(id), changes),
    cancelRequest: (id) => request('POST', '/api/requests/' + encodeURIComponent(id) + '/cancel'),

    runMatches: () => request('POST', '/api/matches/run'),
    listMatches: () => request('GET', '/api/matches'),
    getReportSummary: () => request('GET', '/api/reports/summary'),
  };

  /* ------------------------------------------------------------------ DOM helpers */
  // All dynamic text goes through textContent / text nodes, never innerHTML (no XSS).
  function el(tag, props, children) {
    const node = document.createElement(tag);
    Object.entries(props || {}).forEach(([key, value]) => {
      if (value === undefined || value === null || value === false) return;
      if (key === 'class') node.className = value;
      else if (key === 'text') node.textContent = value;
      else if (key.indexOf('on') === 0 && typeof value === 'function') node.addEventListener(key.slice(2), value);
      else node.setAttribute(key, value === true ? '' : value);
    });
    (children || []).forEach((child) => node.append(child));
    return node;
  }

  const i18n = global.SofraI18n;

  function statusLabel(status) {
    return i18n.status(status);
  }

  function statusBadge(status) {
    return el('span', { class: 'badge badge-' + String(status || '').toLowerCase().split('_').join('-'), text: statusLabel(status) });
  }

  // The C++ services join several validation problems into one text ("a; b; c"): show one line per problem.
  function splitProblems(lines) {
    return lines.reduce((all, line) => all.concat(String(line).split(/;\s*/).filter(Boolean)), []);
  }

  // Human-readable (and translated) lines for an error thrown by SofraApi.
  function messageList(error) {
    if (error && error.code === 'network') return [i18n.t('error.network')];
    if (error && error.code === 'unexpected') return [i18n.t('error.unexpected')];
    if (error && error.errors) return splitProblems(error.errors).map(i18n.serverMessage);
    return [error && error.message ? i18n.serverMessage(error.message) : i18n.t('error.generic')];
  }

  // Shows a one-off message (success / error) in an aria-live region.
  function showMessage(region, kind, lines) {
    region.replaceChildren();
    const items = Array.isArray(lines) ? lines : [lines];
    const box = el('div', { class: 'message message-' + kind, role: kind === 'error' ? 'alert' : 'status' });
    items.forEach((line) => box.append(el('p', { text: line })));
    region.append(box);
  }

  function clearMessage(region) {
    region.replaceChildren();
  }

  // Page "state" area: loading / empty / error (with Retry).
  function showLoading(stateEl, text) {
    stateEl.replaceChildren(el('p', { class: 'state state-loading', text: text || i18n.t('common.loading') }));
  }
  function showEmpty(stateEl, text) {
    stateEl.replaceChildren(el('p', { class: 'state state-empty', text: text }));
  }
  function showError(stateEl, error, retry) {
    const children = [el('p', { text: messageList(error).join(' ') })];
    if (retry) children.push(el('button', { type: 'button', class: 'btn', text: i18n.t('common.tryAgain'), onclick: retry }));
    stateEl.replaceChildren(el('div', { class: 'state state-error', role: 'alert' }, children));
  }
  function clearState(stateEl) {
    stateEl.replaceChildren();
  }

  function setBusy(button, busy, busyText) {
    if (!button) return;
    if (busy) {
      button.dataset.label = button.textContent;
      if (busyText) button.textContent = busyText;
    } else if (button.dataset.label) {
      button.textContent = button.dataset.label;
    }
    button.disabled = busy;
    button.setAttribute('aria-busy', busy ? 'true' : 'false');
  }

  function table(headers, rows, caption) {
    const head = el('tr', {}, headers.map((h) => el('th', { scope: 'col', text: h })));
    const body = rows.map((cells) => el('tr', {}, cells.map((cell) => el('td', {}, [cell instanceof Node ? cell : document.createTextNode(String(cell))]))));
    const children = [];
    if (caption) children.push(el('caption', { class: 'sr-only', text: caption }));
    children.push(el('thead', {}, [head]), el('tbody', {}, body));
    return el('div', { class: 'table-wrap' }, [el('table', {}, children)]);
  }

  function fillSelect(select, values, labelFn) {
    select.replaceChildren(...values.map((v) => el('option', { value: v, text: labelFn ? labelFn(v) : v })));
  }

  /* ---- "pick from a list, or Other..." fields ---- */
  const OTHER = '__other__';

  // Fills <select> with `items` ({value}) keeping the current choice; optional blank first option and Other....
  function fillChoice(select, items, labelFn, options) {
    const opts = options || {};
    const previous = select.value;
    const nodes = [];
    if (opts.blankLabel !== undefined) nodes.push(el('option', { value: '', text: opts.blankLabel }));
    items.forEach((item) => nodes.push(el('option', { value: item.value, text: labelFn(item.value) })));
    if (opts.other) nodes.push(el('option', { value: OTHER, text: i18n.t('common.other') }));
    select.replaceChildren(...nodes);
    if (previous && Array.from(select.options).some((o) => o.value === previous)) select.value = previous;
  }

  function bindOther(select, otherInput) {
    const sync = () => { otherInput.hidden = select.value !== OTHER; if (otherInput.hidden) otherInput.value = ''; };
    select.addEventListener('change', sync);
    sync();
    return sync;
  }

  function readChoice(select, otherInput) {
    return select.value === OTHER ? otherInput.value.trim() : select.value;
  }

  function setChoice(select, otherInput, value, isKnown) {
    if (!value) { select.value = ''; if (select.value !== '') select.selectedIndex = 0; }
    else if (isKnown(value)) select.value = value;
    else { select.value = OTHER; otherInput.value = value; }
    otherInput.hidden = select.value !== OTHER;
  }

  global.SofraApi = SofraApi;
  global.SofraUi = {
    el, statusLabel, statusBadge, messageList, showMessage, clearMessage,
    showLoading, showEmpty, showError, clearState, setBusy, table, fillSelect,
    fillChoice, bindOther, readChoice, setChoice, OTHER,
  };
})(window);
