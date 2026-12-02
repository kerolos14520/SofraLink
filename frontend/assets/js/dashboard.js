/* Dashboard: numbers come from GET /api/reports/summary, latest matches from GET /api/matches. */
(function () {
  'use strict';
  const api = SofraApi;
  const ui = SofraUi;
  const stateEl = document.getElementById('state');
  const messageEl = document.getElementById('message');
  const summaryEl = document.getElementById('summary');
  const cardsEl = document.getElementById('cards');
  const recentPanel = document.getElementById('recent-panel');
  const recentEl = document.getElementById('recent');
  const refreshBtn = document.getElementById('refresh');

  function card(title, value, sub) {
    return ui.el('div', { class: 'card' }, [
      ui.el('h2', { text: title }),
      ui.el('p', { class: 'value', text: String(value) }),
      ui.el('p', { class: 'sub', text: sub }),
    ]);
  }

  function renderSummary(s) {
    cardsEl.replaceChildren(
      card('Total donations', s.totalDonations,
        'Received ' + s.receivedDonations + ' - Accepted ' + s.acceptedDonations + ' - Rejected ' + s.rejectedDonations),
      card('Available quantity', s.totalAvailableQuantity, 'In donations that are not rejected or cancelled'),
      card('Pending requests', s.pendingRequests, 'Of ' + s.totalRequests + ' requests - ' + s.fulfilledRequests + ' fulfilled'),
      card('Matches', s.totalMatches, 'Proposed ' + s.proposedMatches + ' - Completed ' + s.completedMatches),
      card('Allocated quantity', s.totalAllocatedQuantity, 'In matches that are not rejected or cancelled')
    );
    summaryEl.hidden = false;
  }

  function renderRecent(matches) {
    if (!matches.length) {
      recentEl.replaceChildren(ui.el('p', { class: 'state state-empty', text: 'No matches yet. Run matching from the Matching page.' }));
    } else {
      const latest = matches.slice(-5).reverse();
      recentEl.replaceChildren(
        ui.table(
          ['Match', 'Donation', 'Request', 'Quantity', 'Status'],
          latest.map((m) => ['#' + m.matchId, '#' + m.donationId, '#' + m.requestId, m.allocatedQuantity, ui.statusBadge(m.status)]),
          'Latest matches'
        )
      );
    }
    recentPanel.hidden = false;
  }

  async function load() {
    ui.clearMessage(messageEl);
    ui.showLoading(stateEl, 'Loading dashboard...');
    ui.setBusy(refreshBtn, true);
    summaryEl.hidden = true;
    recentPanel.hidden = true;
    try {
      const [summary, matches] = await Promise.all([api.getReportSummary(), api.listMatches()]);
      ui.clearState(stateEl);
      renderSummary(summary);
      renderRecent(matches);
    } catch (error) {
      ui.showError(stateEl, error, load);
    } finally {
      ui.setBusy(refreshBtn, false);
    }
  }

  refreshBtn.addEventListener('click', load);
  load();
})();
