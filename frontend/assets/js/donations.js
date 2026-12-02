/* Donations page: list, add, details, edit, cancel, change status.
 * Every rule (validation, allowed status changes) is enforced by the C++ API; this file only shows its answers. */
(function () {
  'use strict';
  const api = SofraApi;
  const ui = SofraUi;

  const STATUSES = ['SUBMITTED', 'UNDER_REVIEW', 'ACCEPTED', 'RECEIVED', 'AGGREGATED', 'PACKED', 'HANDED_OVER', 'DELIVERED', 'REJECTED', 'CANCELLED'];
  // UI hint only (which option is pre-selected). The server decides what is really allowed.
  const NEXT_HINT = { SUBMITTED: 'ACCEPTED', UNDER_REVIEW: 'ACCEPTED', ACCEPTED: 'RECEIVED', RECEIVED: 'AGGREGATED', AGGREGATED: 'PACKED', PACKED: 'HANDED_OVER', HANDED_OVER: 'DELIVERED' };

  const $ = (id) => document.getElementById(id);
  const messageEl = $('message'), stateEl = $('state'), listEl = $('list');
  const filterEl = $('filter'), statusFilterEl = $('status-filter');
  const addBtn = $('add-btn'), formPanel = $('form-panel'), formEl = $('donation-form'), formTitle = $('form-title'), saveBtn = $('save-btn');
  const detailsPanel = $('details-panel'), detailsEl = $('details'), nextStatusEl = $('next-status'), statusBtn = $('status-btn');

  let donations = [];
  let editingId = null;
  let detailId = null;

  function visible() {
    const text = filterEl.value.trim().toLowerCase();
    const status = statusFilterEl.value;
    return donations.filter((d) => {
      if (status && d.status !== status) return false;
      if (!text) return true;
      return [d.donorName, d.category, d.location, d.productBatchNumber].some((v) => String(v || '').toLowerCase().includes(text));
    });
  }

  function render() {
    const rows = visible();
    if (!donations.length) {
      listEl.replaceChildren();
      ui.showEmpty(stateEl, 'No donations yet. Use "Add donation" to register the first one.');
      return;
    }
    if (!rows.length) {
      listEl.replaceChildren();
      ui.showEmpty(stateEl, 'No donation matches the current search or status filter.');
      return;
    }
    ui.clearState(stateEl);
    listEl.replaceChildren(
      ui.table(
        ['ID', 'Donor', 'Category', 'Quantity (available / total)', 'Expiry date', 'Batch number', 'Packaging', 'Status', 'Actions'],
        rows.map((d) => [
          d.id, d.donorName, d.category, d.availableQuantity + ' / ' + d.totalQuantity + ' ' + d.unit, d.expiryDate,
          d.productBatchNumber || '-', (d.isSealed ? 'Sealed' : 'Not sealed') + (d.isNonPerishable ? ', non-perishable' : ', perishable'),
          ui.statusBadge(d.status),
          ui.el('span', { class: 'actions' }, [
            ui.el('button', { type: 'button', class: 'btn btn-secondary btn-small', text: 'Details', 'aria-label': 'Details of donation ' + d.id, onclick: () => showDetails(d.id) }),
            ui.el('button', { type: 'button', class: 'btn btn-secondary btn-small', text: 'Edit', 'aria-label': 'Edit donation ' + d.id, onclick: () => openForm(d) }),
            ui.el('button', { type: 'button', class: 'btn btn-danger btn-small', text: 'Cancel', 'aria-label': 'Cancel donation ' + d.id, onclick: () => cancel(d.id) }),
          ]),
        ]),
        'Donations'
      )
    );
  }

  async function load() {
    ui.showLoading(stateEl, 'Loading donations...');
    try {
      donations = await api.listDonations();
      render();
    } catch (error) {
      listEl.replaceChildren();
      ui.showError(stateEl, error, load);
    }
  }

  /* ---- form ---- */
  function openForm(donation) {
    editingId = donation ? donation.id : null;
    formEl.reset();
    $('unit').value = 'kg';
    if (donation) {
      ['donorName', 'category', 'totalQuantity', 'unit', 'expiryDate', 'location', 'productBatchNumber'].forEach((k) => { $(k).value = donation[k]; });
      $('isSealed').checked = donation.isSealed;
      $('isNonPerishable').checked = donation.isNonPerishable;
    }
    formTitle.textContent = donation ? 'Edit donation #' + donation.id : 'Add donation';
    saveBtn.textContent = donation ? 'Save changes' : 'Save donation';
    formPanel.hidden = false;
    addBtn.setAttribute('aria-expanded', 'true');
    $('donorName').focus();
  }
  function closeForm() {
    formPanel.hidden = true;
    editingId = null;
    addBtn.setAttribute('aria-expanded', 'false');
  }
  function readForm() {
    const data = {};
    ['donorName', 'category', 'unit', 'expiryDate', 'location', 'productBatchNumber'].forEach((k) => { data[k] = $(k).value.trim(); });
    if ($('totalQuantity').value !== '') data.totalQuantity = Number($('totalQuantity').value);
    data.isSealed = $('isSealed').checked;
    data.isNonPerishable = $('isNonPerishable').checked;
    return data;
  }

  formEl.addEventListener('submit', async (event) => {
    event.preventDefault();
    ui.clearMessage(messageEl);
    ui.setBusy(saveBtn, true, 'Saving...');
    try {
      const saved = editingId === null ? await api.createDonation(readForm()) : await api.updateDonation(editingId, readForm());
      ui.showMessage(messageEl, 'success', (editingId === null ? 'Donation #' + saved.id + ' created.' : 'Donation #' + saved.id + ' updated.'));
      closeForm();
      await load();
      if (detailId !== null) showDetails(detailId, true);
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error)); // validation messages from the server
    } finally {
      ui.setBusy(saveBtn, false);
    }
  });

  /* ---- details + status ---- */
  async function showDetails(id, quiet) {
    try {
      const d = await api.getDonation(id);
      detailId = d.id;
      const fields = [
        ['ID', d.id], ['Donor', d.donorName], ['Category', d.category], ['Total quantity', d.totalQuantity + ' ' + d.unit],
        ['Available quantity', d.availableQuantity + ' ' + d.unit], ['Expiry date', d.expiryDate], ['Location', d.location],
        ['Product batch number', d.productBatchNumber || '-'], ['Packaging', d.isSealed ? 'Sealed' : 'Not sealed'],
        ['Shelf life', d.isNonPerishable ? 'Non-perishable' : 'Perishable'], ['Created at', d.createdAt],
      ];
      const dl = ui.el('dl', { class: 'details' });
      fields.forEach(([k, v]) => dl.append(ui.el('dt', { text: k }), ui.el('dd', { text: String(v) })));
      dl.append(ui.el('dt', { text: 'Status' }), ui.el('dd', {}, [ui.statusBadge(d.status)]));
      detailsEl.replaceChildren(dl);
      const options = STATUSES.filter((s) => s !== d.status && s !== 'CANCELLED');
      ui.fillSelect(nextStatusEl, options, ui.statusLabel);
      if (NEXT_HINT[d.status] && options.includes(NEXT_HINT[d.status])) nextStatusEl.value = NEXT_HINT[d.status];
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
      const d = await api.updateDonation(detailId, { status: nextStatusEl.value });
      ui.showMessage(messageEl, 'success', 'Donation #' + d.id + ' is now ' + ui.statusLabel(d.status) + '.');
      await load();
      await showDetails(d.id, true);
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error)); // e.g. a status change the workflow does not allow
    } finally {
      ui.setBusy(statusBtn, false);
    }
  });

  async function cancel(id) {
    if (!window.confirm('Cancel donation #' + id + '? The record is kept but can no longer be used.')) return;
    ui.clearMessage(messageEl);
    try {
      await api.cancelDonation(id);
      ui.showMessage(messageEl, 'success', 'Donation #' + id + ' cancelled.');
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
  load();
})();
