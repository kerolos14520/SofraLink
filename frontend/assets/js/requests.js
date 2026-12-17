/* Requests page: list, add, edit, cancel and approve/reject. Validation and status rules are enforced by the
 * C++ API; this file only shows its answers. */
(function () {
  'use strict';
  const api = SofraApi, ui = SofraUi, i18n = SofraI18n, catalog = SofraCatalog, t = i18n.t;

  const FINISHED = ['FULFILLED', 'REJECTED', 'CANCELLED'];

  const $ = (id) => document.getElementById(id);
  const messageEl = $('message'), stateEl = $('state'), listEl = $('list'), filterEl = $('filter');
  const addBtn = $('add-btn'), formPanel = $('form-panel'), formEl = $('request-form'), formTitle = $('form-title'), saveBtn = $('save-btn');
  const orgSel = $('organizationSelect'), orgOther = $('organizationOther');
  const categorySel = $('categorySelect'), categoryOther = $('categoryOther'), unitSel = $('unitSelect'), urgencySel = $('urgencyLevel');

  let requests = [];
  let editingId = null;
  let loadError = null;
  let loaded = false;

  const urgencyLabel = (n) => n + ' - ' + t('urgency.' + n);

  function visible() {
    const text = filterEl.value.trim().toLowerCase();
    if (!text) return requests;
    return requests.filter((r) => [r.organizationName, catalog.orgLabel(r.organizationName), r.category, catalog.categoryLabel(r.category), r.location]
      .some((value) => String(value || '').toLowerCase().includes(text)));
  }

  function actionsFor(r) {
    if (FINISHED.indexOf(r.status) !== -1) return '';
    const buttons = [];
    if (r.status === 'PENDING') {
      buttons.push(ui.el('button', { type: 'button', class: 'btn btn-small', text: t('action.APPROVED'), onclick: () => changeStatus(r.id, 'APPROVED') }));
      buttons.push(ui.el('button', { type: 'button', class: 'btn btn-danger btn-small', text: t('action.REJECTED'), onclick: () => changeStatus(r.id, 'REJECTED') }));
    }
    buttons.push(ui.el('button', { type: 'button', class: 'btn btn-secondary btn-small', text: t('common.edit'), 'aria-label': t('common.edit') + ' #' + r.id, onclick: () => openForm(r) }));
    buttons.push(ui.el('button', { type: 'button', class: 'btn btn-danger btn-small', text: t('common.cancel'), 'aria-label': t('common.cancel') + ' #' + r.id, onclick: () => cancel(r.id) }));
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
    if (!requests.length) { listEl.replaceChildren(); ui.showEmpty(stateEl, t('req.empty')); return; }
    if (!rows.length) { listEl.replaceChildren(); ui.showEmpty(stateEl, t('req.noResults')); return; }
    ui.clearState(stateEl);
    listEl.replaceChildren(
      ui.table(
        [t('common.id'), t('req.colOrganization'), t('req.colCategory'), t('req.colQuantity'), t('req.colUrgency'), t('req.colNeededBy'), t('common.status'), t('common.actions')],
        rows.map((r) => [
          r.id,
          catalog.orgLabel(r.organizationName),
          catalog.categoryLabel(r.category),
          r.remainingQuantity + ' / ' + r.requestedQuantity + ' ' + catalog.unitLabel(r.unit),
          urgencyLabel(r.urgencyLevel),
          r.neededByDate,
          ui.statusBadge(r.status),
          actionsFor(r),
        ]),
        t('req.table')
      )
    );
  }

  async function load() {
    ui.showLoading(stateEl, t('req.loading'));
    try {
      requests = await api.listRequests();
      loadError = null;
      loaded = true;
    } catch (error) {
      loadError = error;
    }
    render();
  }

  /* ---- form ---- */
  function fillLists() {
    ui.fillChoice(orgSel, catalog.organizations, catalog.orgLabel, { other: true });
    ui.fillChoice(categorySel, catalog.categories, catalog.categoryLabel, { other: true });
    ui.fillChoice(unitSel, catalog.units, catalog.unitLabel);
    ui.fillChoice(urgencySel, [1, 2, 3, 4, 5].map((n) => ({ value: String(n) })), (v) => urgencyLabel(v));
  }
  const syncOrgOther = ui.bindOther(orgSel, orgOther);
  const syncCategoryOther = ui.bindOther(categorySel, categoryOther);
  categorySel.addEventListener('change', () => {
    const unit = catalog.defaultUnit(categorySel.value);
    if (unit) unitSel.value = unit; // convenience only: still editable
  });

  function setFormTexts() {
    formTitle.textContent = editingId === null ? t('req.formAdd') : t('req.formEdit', { id: editingId });
    saveBtn.textContent = editingId === null ? t('req.save') : t('req.saveChanges');
  }

  function openForm(request) {
    editingId = request ? request.id : null;
    formEl.reset();
    fillLists();
    urgencySel.value = '3';
    if (request) {
      ui.setChoice(orgSel, orgOther, request.organizationName, catalog.isKnownOrg);
      ui.setChoice(categorySel, categoryOther, request.category, catalog.isKnownCategory);
      $('requestedQuantity').value = request.requestedQuantity;
      if (!Array.from(unitSel.options).some((o) => o.value === request.unit)) unitSel.append(ui.el('option', { value: request.unit, text: request.unit }));
      unitSel.value = request.unit;
      urgencySel.value = String(request.urgencyLevel);
      $('neededByDate').value = request.neededByDate;
      $('location').value = request.location;
    } else {
      orgSel.selectedIndex = 0;
      categorySel.selectedIndex = 0;
      unitSel.value = catalog.defaultUnit(categorySel.value) || 'kg';
    }
    syncOrgOther();
    syncCategoryOther();
    setFormTexts();
    formPanel.hidden = false;
    addBtn.setAttribute('aria-expanded', 'true');
    orgSel.focus();
  }
  function closeForm() {
    formPanel.hidden = true;
    editingId = null;
    addBtn.setAttribute('aria-expanded', 'false');
  }

  function readForm() {
    const data = {
      organizationName: catalog.canonicalOrg(ui.readChoice(orgSel, orgOther)),
      category: catalog.canonicalCategory(ui.readChoice(categorySel, categoryOther)),
      unit: unitSel.value,
      urgencyLevel: Number(urgencySel.value),
      neededByDate: $('neededByDate').value,
      location: $('location').value.trim(),
    };
    if ($('requestedQuantity').value !== '') data.requestedQuantity = Number($('requestedQuantity').value);
    return data;
  }

  formEl.addEventListener('submit', async (event) => {
    event.preventDefault();
    ui.clearMessage(messageEl);
    ui.setBusy(saveBtn, true, t('common.saving'));
    try {
      const wasNew = editingId === null;
      const saved = wasNew ? await api.createRequest(readForm()) : await api.updateRequest(editingId, readForm());
      ui.showMessage(messageEl, 'success', t(wasNew ? 'req.created' : 'req.updated', { id: saved.id }));
      closeForm();
      await load();
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    } finally {
      ui.setBusy(saveBtn, false);
      setFormTexts();
    }
  });

  /* ---- row actions ---- */
  async function changeStatus(id, status) {
    ui.clearMessage(messageEl);
    try {
      const r = await api.updateRequest(id, { status });
      ui.showMessage(messageEl, 'success', t('req.statusNow', { id: r.id, status: i18n.status(r.status) }));
      await load();
    } catch (error) {
      ui.showMessage(messageEl, 'error', ui.messageList(error));
    }
  }

  async function cancel(id) {
    if (!window.confirm(t('req.confirmCancel', { id }))) return;
    ui.clearMessage(messageEl);
    try {
      await api.cancelRequest(id);
      ui.showMessage(messageEl, 'success', t('req.cancelled', { id }));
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
  if (new URLSearchParams(window.location.search).get('new') === '1') openForm(null); // "We need food" shortcut
})();
