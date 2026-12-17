/* Matching page: POST /api/matches/run, GET /api/matches. The matching algorithm lives in C++ only. */
(function () {
  'use strict';
  const api = SofraApi, ui = SofraUi, i18n = SofraI18n, catalog = SofraCatalog, t = i18n.t;
  const stateEl = document.getElementById('state');
  const messageEl = document.getElementById('message');
  const listEl = document.getElementById('list');
  const runBtn = document.getElementById('run-btn');

  let matches = [];
  let donations = new Map();
  let requests = new Map();
  let loadError = null;
  let loaded = false;
  let running = false;

  function render() {
    if (loadError) {
      listEl.replaceChildren();
      ui.showError(stateEl, new api.ApiError(loadError.message, loadError.status, loadError.errors, loadError.code), loadAll);
      return;
    }
    if (!loaded) return;
    if (!matches.length) {
      listEl.replaceChildren();
      ui.showEmpty(stateEl, t('mat.empty'));
      return;
    }
    ui.clearState(stateEl);
    listEl.replaceChildren(
      ui.table(
        [t('mat.colMatch'), t('mat.colDonation'), t('mat.colRequest'), t('mat.colQuantity'), t('common.status'), t('mat.colWhy')],
        matches.map((m) => {
          const d = donations.get(m.donationId);
          const r = requests.get(m.requestId);
          return [
            '#' + m.matchId,
            ui.el('span', {}, [
              document.createTextNode('#' + m.donationId + (d ? ' - ' + catalog.categoryLabel(d.category) : '')),
              d ? ui.el('span', { class: 'cell-sub', text: d.donorName }) : '',
            ]),
            ui.el('span', {}, [
              document.createTextNode('#' + m.requestId + (r ? ' - ' + catalog.orgLabel(r.organizationName) : '')),
              r ? ui.el('span', { class: 'cell-sub', text: catalog.categoryLabel(r.category) }) : '',
            ]),
            m.allocatedQuantity + (d ? ' ' + catalog.unitLabel(d.unit) : ''),
            ui.statusBadge(m.status),
            ui.el('details', { class: 'why' }, [
              ui.el('summary', { text: t('mat.why') }),
              ui.el('p', { text: i18n.explanation(m.explanation, catalog) }),
            ]),
          ];
        }),
        t('mat.table')
      )
    );
  }

  async function loadAll() {
    ui.showLoading(stateEl, t('mat.loading'));
    try {
      const [m, d, r] = await Promise.all([api.listMatches(), api.listDonations(), api.listRequests()]);
      matches = m;
      donations = new Map(d.map((x) => [x.id, x]));
      requests = new Map(r.map((x) => [x.id, x]));
      loadError = null;
      loaded = true;
    } catch (error) {
      loadError = error;
    }
    render();
  }

  async function run() {
    if (running) return; // ignore repeated clicks while waiting for the server
    running = true;
    ui.setBusy(runBtn, true, t('mat.running'));
    ui.clearMessage(messageEl);
    try {
      const created = await api.runMatches();
      await loadAll();
      if (loadError) return;
      ui.showMessage(messageEl, 'success', created.length ? t('mat.done', { n: created.length }) : t('mat.none'));
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    } finally {
      running = false;
      ui.setBusy(runBtn, false);
    }
  }

  runBtn.addEventListener('click', run);
  i18n.onChange(() => { ui.clearMessage(messageEl); render(); });
  loadAll();
})();
