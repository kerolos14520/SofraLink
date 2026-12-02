/* Requests page: list, add, details, edit, cancel, change status.
 * Validation and status rules are enforced by the C++ API; this file only shows its answers. */
(function () {
  'use strict';
  const api = SofraApi;
  const ui = SofraUi;

  const STATUSES = ['PENDING', 'APPROVED', 'PARTIALLY_FULFILLED', 'FULFILLED', 'REJECTED', 'CANCELLED'];
  // Decisions a person can take from the UI. FULFILLED / PARTIALLY_FULFILLED are set by allocation, not here.
  const DECISIONS = ['APPROVED', 'REJECTED'];
  const URGENCY_LABELS = { 1: '1 - Low', 2: '2 - Normal', 3: '3 - Medium', 4: '4 - High', 5: '5 - Critical' };

  const $ = (id) => document.getElementById(id);
  const messageEl = $('message'), stateEl = $('state'), listEl = $('list');
  const filterEl = $('filter'), statusFilterEl = $('status-filter');
  const addBtn = $('add-btn'), formPanel = $('form-panel'), formEl = $('request-form'), formTitle = $('form-title'), saveBtn = $('save-btn');
  const detailsPanel = $('details-panel'), detailsEl = $('details'), nextStatusEl = $('next-status'), statusBtn = $('status-btn');

  let requests = [];
  let editingId = null;
  let detailId = null;

  function visible() {
    const text = filterEl.value.trim().toLowerCase();
    const status = statusFilterEl.value;
    return requests.filter((r) => {
      if (status && r.status !== status) return false;
      if (!text) return true;
      return [r.organizationName, r.category, r.location].some((v) => String(v || '').toLowerCase().includes(text));
    });
  }

  function render() {
    const rows = visible();
    if (!requests.length) {
      listEl.replaceChildren();
      ui.showEmpty(stateEl, 'No requests yet. Use "Add request" to register the first one.');
      return;
    }
    if (!rows.length) {
      listEl.replaceChildren();
      ui.showEmpty(stateEl, 'No request matches the current search or status filter.');
      return;
    }
    ui.clearState(stateEl);
    listEl.replaceChildren(
      ui.table(
        ['ID', 'Organization', 'Category', 'Requested', 'Remaining', 'Urgency', 'Needed by', 'Status', 'Actions'],
        rows.map((r) => [
          r.id, r.organizationName, r.category, r.requestedQuantity + ' ' + r.unit, r.remainingQuantity + ' ' + r.unit,
          URGENCY_LABELS[r.urgencyLevel] || String(r.urgencyLevel), r.neededByDate, ui.statusBadge(r.status),
          ui.el('span', { class: 'actions' }, [
            ui.el('button', { type: 'button', class: 'btn btn-secondary btn-small', text: 'Details', 'aria-label': 'Details of request ' + r.id, onclick: () => showDetails(r.id) }),
            ui.el('button', { type: 'button', class: 'btn btn-secondary btn-small', text: 'Edit', 'aria-label': 'Edit request ' + r.id, onclick: () => openForm(r) }),
            ui.el('button', { type: 'button', class: 'btn btn-danger btn-small', text: 'Cancel', 'aria-label': 'Cancel request ' + r.id, onclick: () => cancel(r.id) }),
          ]),
        ]),
        'Requests'
      )
    );
  }

  async function load() {
    ui.showLoading(stateEl, 'Loading requests...');
    try {
      requests = await api.listRequests();
      render();
    } catch (error) {
      listEl.replaceChildren();
      ui.showError(stateEl, error, load);
    }
  }

  function openForm(request) {
    editingId = request ? request.id : null;
    formEl.reset();
    $('unit').value = 'kg';
    $('urgencyLevel').value = '3';
    if (request) {
      ['organizationName', 'category', 'requestedQuantity', 'unit', 'neededByDate', 'location'].forEach((k) => { $(k).value = request[k]; });
      $('urgencyLevel').value = String(request.urgencyLevel);
    }
    formTitle.textContent = request ? 'Edit request #' + request.id : 'Add request';
    saveBtn.textContent = request ? 'Save changes' : 'Save request';
    formPanel.hidden = false;
    addBtn.setAttribute('aria-expanded', 'true');
    $('organizationName').focus();
  }
  function closeForm() {
    formPanel.hidden = true;
    editingId = null;
    addBtn.setAttribute('aria-expanded', 'false');
  }
  function readForm() {
    const data = {};
    ['organizationName', 'category', 'unit', 'neededByDate', 'location'].forEach((k) => { data[k] = $(k).value.trim(); });
    if ($('requestedQuantity').value !== '') data.requestedQuantity = Number($('requestedQuantity').value);
    data.urgencyLevel = Number($('urgencyLevel').value);
    return data;
  }

  formEl.addEventListener('submit', async (event) => {
    event.preventDefault();
    ui.clearMessage(messageEl);
    ui.setBusy(saveBtn, true, 'Saving...');
    try {
      const saved = editingId === null ? await api.createRequest(readForm()) : await api.updateRequest(editingId, readForm());
      ui.showMessage(messageEl, 'success', editingId === null ? 'Request #' + saved.id + ' created.' : 'Request #' + saved.id + ' updated.');
      closeForm();
      await load();
      if (detailId !== null) showDetails(detailId, true);
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    } finally {
      ui.setBusy(saveBtn, false);
    }
  });

  async function showDetails(id, quiet) {
    try {
      const r = await api.getRequest(id);
      detailId = r.id;
      const fields = [
        ['ID', r.id], ['Organization', r.organizationName], ['Category', r.category], ['Requested quantity', r.requestedQuantity + ' ' + r.unit],
        ['Remaining quantity', r.remainingQuantity + ' ' + r.unit], ['Urgency level', URGENCY_LABELS[r.urgencyLevel] || r.urgencyLevel],
        ['Needed by', r.neededByDate], ['Location', r.location], ['Created at', r.createdAt],
      ];
      const dl = ui.el('dl', { class: 'details' });
      fields.forEach(([k, v]) => dl.append(ui.el('dt', { text: k }), ui.el('dd', { text: String(v) })));
      dl.append(ui.el('dt', { text: 'Status' }), ui.el('dd', {}, [ui.statusBadge(r.status)]));
      detailsEl.replaceChildren(dl);
      ui.fillSelect(nextStatusEl, DECISIONS, ui.statusLabel);
      detailsPanel.hidden = false;
      if (!quiet) detailsPanel.scrollIntoView({ block: 'nearest' });
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    }
  }

  statusBtn.addEventListener('click', async () => {
    if (detailId === null) return;
    ui.clearMessage(messageEl);
    ui.setBusy(statusBtn, true, 'Updating...');
    try {
      const r = await api.updateRequest(detailId, { status: nextStatusEl.value });
      ui.showMessage(messageEl, 'success', 'Request #' + r.id + ' is now ' + ui.statusLabel(r.status) + '.');
      await load();
      await showDetails(r.id, true);
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    } finally {
      ui.setBusy(statusBtn, false);
    }
  });

  async function cancel(id) {
    if (!window.confirm('Cancel request #' + id + '? The record is kept but can no longer be matched.')) return;
    ui.clearMessage(messageEl);
    try {
      await api.cancelRequest(id);
      ui.showMessage(messageEl, 'success', 'Request #' + id + ' cancelled.');
      await load();
      if (detailId === id) showDetails(id, true);
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    }
  }

  addBtn.addEventListener('click', () => (formPanel.hidden ? openForm(null) : closeForm()));
  $('cancel-form-btn').addEventListener('click', closeForm);
  $('close-details-btn').addEventListener('click', () => { detailsPanel.hidden = true; detailId = null; });
  filterEl.addEventListener('input', render);
  statusFilterEl.addEventListener('change', render);
  ui.fillSelect(statusFilterEl, [''].concat(STATUSES), (s) => (s ? ui.statusLabel(s) : 'All statuses'));
  ui.fillSelect($('urgencyLevel'), ['1', '2', '3', '4', '5'], (v) => URGENCY_LABELS[v]);
  load();
})();
