/* Dashboard: numbers come from GET /api/reports/summary, latest matches from GET /api/matches. */
(function () {
  'use strict';
  const api = SofraApi, ui = SofraUi, i18n = SofraI18n, t = i18n.t;
  const stateEl = document.getElementById('state');
  const summaryEl = document.getElementById('summary');
  const cardsEl = document.getElementById('cards');
  const recentPanel = document.getElementById('recent-panel');
  const recentEl = document.getElementById('recent');

  let data = null;
  let loadError = null;

  function card(title, value, sub) {
    return ui.el('div', { class: 'card' }, [
      ui.el('h2', { text: title }),
      ui.el('p', { class: 'value', text: String(value) }),
      ui.el('p', { class: 'sub', text: sub }),
    ]);
  }

  function render() {
    if (loadError) {
      summaryEl.hidden = true;
      recentPanel.hidden = true;
      ui.showError(stateEl, new api.ApiError(loadError.message, loadError.status, loadError.errors, loadError.code), load);
      return;
    }
    if (!data) return;
    const s = data.summary;
    ui.clearState(stateEl);
    cardsEl.replaceChildren(
      card(t('dash.donations'), s.totalDonations, t('dash.donationsSub', { received: s.receivedDonations, accepted: s.acceptedDonations, rejected: s.rejectedDonations })),
      card(t('dash.available'), s.totalAvailableQuantity, t('dash.availableSub')),
      card(t('dash.pending'), s.pendingRequests, t('dash.pendingSub', { total: s.totalRequests, fulfilled: s.fulfilledRequests })),
      card(t('dash.matches'), s.totalMatches, t('dash.matchesSub', { proposed: s.proposedMatches, completed: s.completedMatches, allocated: s.totalAllocatedQuantity }))
    );
    summaryEl.hidden = false;

    if (!data.matches.length) {
      recentEl.replaceChildren(ui.el('p', { class: 'state state-empty', text: t('dash.noMatches') }));
    } else {
      const latest = data.matches.slice(-5).reverse();
      recentEl.replaceChildren(
        ui.table(
          [t('mat.colMatch'), t('mat.colDonation'), t('mat.colRequest'), t('mat.colQuantity'), t('common.status')],
          latest.map((m) => ['#' + m.matchId, '#' + m.donationId, '#' + m.requestId, m.allocatedQuantity, ui.statusBadge(m.status)]),
          t('dash.latest')
        )
      );
    }
    recentPanel.hidden = false;
  }

  async function load() {
    ui.showLoading(stateEl, t('dash.loading'));
    summaryEl.hidden = true;
    recentPanel.hidden = true;
    try {
      const [summary, matches] = await Promise.all([api.getReportSummary(), api.listMatches()]);
      data = { summary, matches };
      loadError = null;
    } catch (error) {
      loadError = error;
    }
    render();
  }

  i18n.onChange(render);
  load();
})();
