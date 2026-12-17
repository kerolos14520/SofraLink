/* Donations page: list, add (optionally for one specific organization), edit, cancel and move a donation to its
 * next step. Every rule (validation, allowed status changes) is enforced by the C++ API; this file only shows its answers. */
(function () {
  'use strict';
  const api = SofraApi, ui = SofraUi, i18n = SofraI18n, catalog = SofraCatalog, t = i18n.t;

  // UI hint only (which single button is offered). The server decides what is really allowed.
  const NEXT = { SUBMITTED: 'ACCEPTED', UNDER_REVIEW: 'ACCEPTED', ACCEPTED: 'RECEIVED', RECEIVED: 'AGGREGATED', AGGREGATED: 'PACKED', PACKED: 'HANDED_OVER', HANDED_OVER: 'DELIVERED' };
  const CAN_REJECT = ['SUBMITTED', 'UNDER_REVIEW'];
  const FINISHED = ['REJECTED', 'CANCELLED', 'DELIVERED'];

  const $ = (id) => document.getElementById(id);
  const messageEl = $('message'), stateEl = $('state'), listEl = $('list'), filterEl = $('filter');
  const addBtn = $('add-btn'), formPanel = $('form-panel'), formEl = $('donation-form'), formTitle = $('form-title'), saveBtn = $('save-btn');
  const targetSel = $('targetOrganization'), categorySel = $('categorySelect'), categoryOther = $('categoryOther'), unitSel = $('unitSelect');

  let donations = [];
  let editingId = null;
  let loadError = null;
  let loaded = false;

  /* ---- list ---- */
  function visible() {
    const text = filterEl.value.trim().toLowerCase();
    if (!text) return donations;
    return donations.filter((d) => [d.donorName, d.category, catalog.categoryLabel(d.category), d.location, d.targetOrganization, d.targetOrganization && catalog.orgLabel(d.targetOrganization), d.productBatchNumber]
      .some((value) => String(value || '').toLowerCase().includes(text)));
  }

  function actionsFor(d) {
    if (FINISHED.indexOf(d.status) !== -1) return '';
    const buttons = [];
    if (NEXT[d.status]) {
      buttons.push(ui.el('button', { type: 'button', class: 'btn btn-small', text: t('action.' + NEXT[d.status]), onclick: () => changeStatus(d.id, NEXT[d.status]) }));
    }
    if (CAN_REJECT.indexOf(d.status) !== -1) {
      buttons.push(ui.el('button', { type: 'button', class: 'btn btn-danger btn-small', text: t('action.REJECTED'), onclick: () => changeStatus(d.id, 'REJECTED') }));
    }
    buttons.push(ui.el('button', { type: 'button', class: 'btn btn-secondary btn-small', text: t('common.edit'), 'aria-label': t('common.edit') + ' #' + d.id, onclick: () => openForm(d) }));
    buttons.push(ui.el('button', { type: 'button', class: 'btn btn-danger btn-small', text: t('common.cancel'), 'aria-label': t('common.cancel') + ' #' + d.id, onclick: () => cancel(d.id) }));
    return ui.el('div', { class: 'actions' }, buttons);
  }

  function render() {
    if (loadError) {
      listEl.replaceChildren();
      ui.showError(stateEl, new api.ApiError(loadError.message, loadError.status, loadError.errors, loadError.code), load);
      return;
    }
    if (!loaded) return;
    const rows = visible();
    if (!donations.length) { listEl.replaceChildren(); ui.showEmpty(stateEl, t('don.empty')); return; }
    if (!rows.length) { listEl.replaceChildren(); ui.showEmpty(stateEl, t('don.noResults')); return; }
    ui.clearState(stateEl);
    listEl.replaceChildren(
      ui.table(
        [t('common.id'), t('don.colDonor'), t('don.colCategory'), t('don.colQuantity'), t('don.colExpiry'), t('don.colFor'), t('common.status'), t('common.actions')],
        rows.map((d) => [
          d.id,
          d.donorName,
          ui.el('span', {}, [
            document.createTextNode(catalog.categoryLabel(d.category)),
            d.productBatchNumber ? ui.el('span', { class: 'cell-sub', text: t('don.batchLine', { batch: d.productBatchNumber }) }) : '',
          ]),
          d.availableQuantity + ' / ' + d.totalQuantity + ' ' + catalog.unitLabel(d.unit),
          d.expiryDate,
          d.targetOrganization ? catalog.orgLabel(d.targetOrganization) : t('common.anyOrg'),
          ui.statusBadge(d.status),
          actionsFor(d),
        ]),
        t('don.table')
      )
    );
  }

  async function load() {
    ui.showLoading(stateEl, t('don.loading'));
    try {
      donations = await api.listDonations();
      loadError = null;
      loaded = true;
    } catch (error) {
      loadError = error;
    }
    render();
  }

  /* ---- form ---- */
  function fillLists() {
    ui.fillChoice(targetSel, catalog.organizations, catalog.orgLabel, { blankLabel: t('don.targetAny') });
    ui.fillChoice(categorySel, catalog.categories, catalog.categoryLabel, { other: true });
    ui.fillChoice(unitSel, catalog.units, catalog.unitLabel);
  }
  const syncOther = ui.bindOther(categorySel, categoryOther);
  categorySel.addEventListener('change', () => {
    const unit = catalog.defaultUnit(categorySel.value);
    if (unit) unitSel.value = unit; // convenience only: still editable
  });

  function setTarget(value) {
    if (value && !Array.from(targetSel.options).some((o) => o.value === value)) targetSel.append(ui.el('option', { value, text: catalog.orgLabel(value) }));
    targetSel.value = value || '';
  }

  function setFormTexts() {
    formTitle.textContent = editingId === null ? t('don.formAdd') : t('don.formEdit', { id: editingId });
    saveBtn.textContent = editingId === null ? t('don.save') : t('don.saveChanges');
  }

  function openForm(donation) {
    editingId = donation ? donation.id : null;
    formEl.reset();
    fillLists();
    if (donation) {
      $('donorName').value = donation.donorName;
      ui.setChoice(categorySel, categoryOther, donation.category, catalog.isKnownCategory);
      $('totalQuantity').value = donation.totalQuantity;
      if (!Array.from(unitSel.options).some((o) => o.value === donation.unit)) unitSel.append(ui.el('option', { value: donation.unit, text: donation.unit }));
      unitSel.value = donation.unit;
      $('expiryDate').value = donation.expiryDate;
      $('location').value = donation.location;
      $('productBatchNumber').value = donation.productBatchNumber;
      setTarget(donation.targetOrganization);
      $('confirmFood').checked = donation.isSealed && donation.isNonPerishable;
    } else {
      categorySel.selectedIndex = 0;
      unitSel.value = catalog.defaultUnit(categorySel.value) || 'kg';
    }
    syncOther();
    setFormTexts();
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
    const data = {
      donorName: $('donorName').value.trim(),
      category: catalog.canonicalCategory(ui.readChoice(categorySel, categoryOther)),
      unit: unitSel.value,
      expiryDate: $('expiryDate').value,
      location: $('location').value.trim(),
      productBatchNumber: $('productBatchNumber').value.trim(),
      targetOrganization: targetSel.value, // '' = any organization
      isSealed: $('confirmFood').checked,  // one confirmation covers "sealed" and "non-perishable"
      isNonPerishable: $('confirmFood').checked,
    };
    if ($('totalQuantity').value !== '') data.totalQuantity = Number($('totalQuantity').value);
    return data;
  }

  formEl.addEventListener('submit', async (event) => {
    event.preventDefault();
    ui.clearMessage(messageEl);
    ui.setBusy(saveBtn, true, t('common.saving'));
    try {
      const wasNew = editingId === null;
      const saved = wasNew ? await api.createDonation(readForm()) : await api.updateDonation(editingId, readForm());
      ui.showMessage(messageEl, 'success', t(wasNew ? 'don.created' : 'don.updated', { id: saved.id }));
      closeForm();
      await load();
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error)); // validation messages from the server
    } finally {
      ui.setBusy(saveBtn, false);
      setFormTexts();
    }
  });

  /* ---- row actions ---- */
  async function changeStatus(id, status) {
    ui.clearMessage(messageEl);
    try {
      const d = await api.updateDonation(id, { status });
      ui.showMessage(messageEl, 'success', t('don.statusNow', { id: d.id, status: i18n.status(d.status) }));
      await load();
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error)); // e.g. a status change the workflow does not allow
    }
  }

  async function cancel(id) {
    if (!window.confirm(t('don.confirmCancel', { id }))) return;
    ui.clearMessage(messageEl);
    try {
      await api.cancelDonation(id);
      ui.showMessage(messageEl, 'success', t('don.cancelled', { id }));
      await load();
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    }
  }

  addBtn.addEventListener('click', () => (formPanel.hidden ? openForm(null) : closeForm()));
  $('cancel-form-btn').addEventListener('click', closeForm);
  filterEl.addEventListener('input', render);
  i18n.onChange(() => {
    ui.clearMessage(messageEl);
    fillLists();
    setFormTexts();
    render();
  });

  fillLists();
  load();
  if (new URLSearchParams(window.location.search).get('new') === '1') openForm(null); // "I want to donate" shortcut
})();
