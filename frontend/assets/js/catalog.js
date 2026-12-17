/* Fixed lists used by the forms. All organizations below are SIMULATED sample organizations for the university
 * prototype; they are not real and do not represent any official organization.
 * The stored value is always the English text (so a donation and a request always use identical values);
 * only the label shown on screen changes with the language. */
(function (global) {
  'use strict';

  const organizations = [
    { value: 'Sample Relief Organization', ar: 'منظمة الإغاثة النموذجية' },
    { value: 'Sample Community Food Bank', ar: 'بنك الطعام المجتمعي النموذجي' },
    { value: 'Sample Family Aid Association', ar: 'جمعية دعم الأسر النموذجية' },
    { value: 'Sample Hope Kitchen', ar: 'مطبخ الأمل النموذجي' },
    { value: 'Sample Humanitarian Network', ar: 'الشبكة الإنسانية النموذجية' },
  ];

  // Sample accepted categories (docs/accepted-food-rules.md) with their usual unit.
  const categories = [
    { value: 'Rice', ar: 'أرز', unit: 'kg' },
    { value: 'Pasta', ar: 'مكرونة', unit: 'kg' },
    { value: 'Dried legumes', ar: 'بقوليات جافة', unit: 'kg' },
    { value: 'Flour', ar: 'دقيق', unit: 'kg' },
    { value: 'Sugar and salt', ar: 'سكر وملح', unit: 'kg' },
    { value: 'Cooking oil', ar: 'زيت طهي', unit: 'l' },
    { value: 'Canned vegetables', ar: 'خضروات معلبة', unit: 'can' },
    { value: 'Canned legumes', ar: 'بقوليات معلبة', unit: 'can' },
    { value: 'Canned fish', ar: 'سمك معلب', unit: 'can' },
    { value: 'Tomato paste', ar: 'معجون طماطم', unit: 'can' },
    { value: 'Tea', ar: 'شاي', unit: 'box' },
    { value: 'Powdered milk', ar: 'حليب بودرة', unit: 'kg' },
  ];

  const units = [
    { value: 'kg', ar: 'كجم' },
    { value: 'l', ar: 'لتر' },
    { value: 'can', ar: 'علبة' },
    { value: 'box', ar: 'صندوق' },
  ];

  function label(list, value) {
    const item = list.find((entry) => entry.value.toLowerCase() === String(value).trim().toLowerCase());
    if (!item) return String(value);
    return global.SofraI18n && global.SofraI18n.lang === 'ar' ? item.ar : item.value;
  }

  global.SofraCatalog = {
    organizations, categories, units,
    orgLabel: (value) => label(organizations, value),
    categoryLabel: (value) => label(categories, value),
    unitLabel: (value) => label(units, value),
    isKnownOrg: (value) => organizations.some((o) => o.value.toLowerCase() === String(value).trim().toLowerCase()),
    isKnownCategory: (value) => categories.some((c) => c.value.toLowerCase() === String(value).trim().toLowerCase()),
    // Canonical (English) value for a known item, otherwise the text as typed.
    canonicalOrg: (value) => { const o = organizations.find((x) => x.value.toLowerCase() === String(value).trim().toLowerCase()); return o ? o.value : String(value).trim(); },
    canonicalCategory: (value) => { const c = categories.find((x) => x.value.toLowerCase() === String(value).trim().toLowerCase()); return c ? c.value : String(value).trim(); },
    defaultUnit: (category) => { const c = categories.find((x) => x.value.toLowerCase() === String(category).trim().toLowerCase()); return c ? c.unit : null; },
  };
})(window);
