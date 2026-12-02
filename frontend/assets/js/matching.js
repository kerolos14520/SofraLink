/* Matching page: POST /api/matches/run, GET /api/matches. The matching algorithm lives in C++ only. */
(function () {
  'use strict';
  const api = SofraApi;
  const ui = SofraUi;
  const stateEl = document.getElementById('state');
  const messageEl = document.getElementById('message');
  const listEl = document.getElementById('list');
  const runBtn = document.getElementById('run-btn');
  const reloadBtn = document.getElementById('reload-btn');
  let running = false;

  function render(matches) {
    if (!matches.length) {
      listEl.replaceChildren();
      ui.showEmpty(stateEl, 'No matches yet. Add a donation (Received) and a request (Approved), then run matching.');
      return;
    }
    ui.clearState(stateEl);
    listEl.replaceChildren(
      ui.table(
        ['Match ID', 'Donation ID', 'Request ID', 'Allocated quantity', 'Explanation', 'Status'],
        matches.map((m) => [
          m.matchId, m.donationId, m.requestId, m.allocatedQuantity,
          ui.el('span', { class: 'explain', text: m.explanation }), ui.statusBadge(m.status),
        ]),
        'Matches'
      )
    );
  }

  async function loadSaved() {
    ui.showLoading(stateEl, 'Loading matches...');
    try {
      render(await api.listMatches());
    } catch (error) {
      listEl.replaceChildren();
      ui.showError(stateEl, error, loadSaved);
    }
  }

  async function run() {
    if (running) return; // ignore repeated clicks while waiting for the server
    running = true;
    ui.setBusy(runBtn, true, 'Running...');
    ui.clearMessage(messageEl);
    try {
      const created = await api.runMatches();
      render(await api.listMatches());
      ui.showMessage(
        messageEl,
        'success',
        created.length ? created.length + ' proposed match(es) generated.' : 'Matching finished: no eligible donation/request pair was found.'
      );
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    } finally {
      running = false;
      ui.setBusy(runBtn, false);
    }
  }

  runBtn.addEventListener('click', run);
  reloadBtn.addEventListener('click', loadSaved);
  loadSaved();
})();
