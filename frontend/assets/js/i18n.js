/* SofraLink - English / Arabic translation (Arabic switches the whole page to right-to-left).
 * Static text uses data-i18n attributes; dynamic text uses SofraI18n.t(key, params).
 * Stored data (categories, organizations, statuses) always keeps its English value; only the label changes. */
(function (global) {
  'use strict';

  const STORAGE_KEY = 'sofralink.lang';

  const dictionary = {
    en: {
      'site.name': 'SofraLink',
      'skip': 'Skip to main content',
      'nav.label': 'Main navigation',
      'nav.dashboard': 'Dashboard',
      'nav.donations': 'Donations',
      'nav.requests': 'Requests',
      'nav.matching': 'Matching',
      'footer': 'SofraLink - a university prototype with simulated data only. Not affiliated with any real organization.',
      'prefs.language': 'العربية',
      'prefs.languageLabel': 'Switch language to Arabic',
      'prefs.dark': 'Dark mode',
      'prefs.light': 'Light mode',

      'common.loading': 'Loading...',
      'common.tryAgain': 'Try again',
      'common.close': 'Close',
      'common.edit': 'Edit',
      'common.cancel': 'Cancel',
      'common.saving': 'Saving...',
      'common.updating': 'Updating...',
      'common.id': '#',
      'common.status': 'Status',
      'common.actions': 'Actions',
      'common.search': 'Search',
      'common.anyOrg': 'Any organization',
      'common.other': 'Other...',
      'error.network': 'Cannot reach the SofraLink server. Start the C++ server (SofraLink / SofraLink.exe) and try again.',
      'error.unexpected': 'The server sent an unexpected response.',
      'error.generic': 'Something went wrong. Please try again.',

      'dash.title': 'Welcome to SofraLink',
      'dash.subtitle': 'Connect food donations with organizations that need them.',
      'dash.iDonate': 'I want to donate',
      'dash.weNeed': 'We need food',
      'dash.donations': 'Donations',
      'dash.donationsSub': '{received} received, {accepted} accepted, {rejected} rejected',
      'dash.available': 'Available food',
      'dash.availableSub': 'In donations that are not rejected or cancelled',
      'dash.pending': 'Pending requests',
      'dash.pendingSub': '{total} requests in total, {fulfilled} fulfilled',
      'dash.matches': 'Matches',
      'dash.matchesSub': '{proposed} proposed, {completed} completed, {allocated} allocated',
      'dash.latest': 'Latest matches',
      'dash.noMatches': 'No matches yet.',
      'dash.goMatching': 'Go to matching',
      'dash.loading': 'Loading dashboard...',

      'don.title': 'Donations',
      'don.searchLabel': 'Search donations',
      'don.searchPlaceholder': 'Category, donor, organization or location',
      'don.add': 'Add donation',
      'don.formAdd': 'Add donation',
      'don.formEdit': 'Edit donation #{id}',
      'don.donor': 'Donor name',
      'don.target': 'Donate to',
      'don.targetAny': 'Any organization (matched automatically)',
      'don.category': 'Food category',
      'don.categoryOther': 'Category name',
      'don.quantity': 'Quantity',
      'don.unit': 'Unit',
      'don.expiry': 'Expiry date',
      'don.location': 'Location',
      'don.batch': 'Batch number (optional)',
      'don.confirm': 'I confirm the food is sealed in its original packaging and is non-perishable.',
      'don.save': 'Save donation',
      'don.saveChanges': 'Save changes',
      'don.colDonor': 'Donor',
      'don.colCategory': 'Category',
      'don.colQuantity': 'Quantity',
      'don.colExpiry': 'Expires',
      'don.colFor': 'For',
      'don.batchLine': 'Batch: {batch}',
      'don.empty': 'No donations yet. Use "Add donation" to register the first one.',
      'don.noResults': 'No donation matches your search.',
      'don.loading': 'Loading donations...',
      'don.created': 'Donation #{id} created.',
      'don.updated': 'Donation #{id} updated.',
      'don.statusNow': 'Donation #{id} is now {status}.',
      'don.cancelled': 'Donation #{id} cancelled.',
      'don.confirmCancel': 'Cancel donation #{id}? The record is kept but can no longer be used.',
      'don.table': 'Donations',

      'req.title': 'Requests',
      'req.searchLabel': 'Search requests',
      'req.searchPlaceholder': 'Organization, category or location',
      'req.add': 'Add request',
      'req.formAdd': 'Add request',
      'req.formEdit': 'Edit request #{id}',
      'req.organization': 'Organization',
      'req.orgOther': 'Organization name',
      'req.category': 'Food category',
      'req.categoryOther': 'Category name',
      'req.quantity': 'Requested quantity',
      'req.unit': 'Unit',
      'req.urgency': 'Urgency',
      'req.neededBy': 'Needed by',
      'req.location': 'Location',
      'req.save': 'Save request',
      'req.saveChanges': 'Save changes',
      'req.colOrganization': 'Organization',
      'req.colCategory': 'Category',
      'req.colQuantity': 'Remaining / requested',
      'req.colUrgency': 'Urgency',
      'req.colNeededBy': 'Needed by',
      'req.empty': 'No requests yet. Use "Add request" to register the first one.',
      'req.noResults': 'No request matches your search.',
      'req.loading': 'Loading requests...',
      'req.created': 'Request #{id} created.',
      'req.updated': 'Request #{id} updated.',
      'req.statusNow': 'Request #{id} is now {status}.',
      'req.cancelled': 'Request #{id} cancelled.',
      'req.confirmCancel': 'Cancel request #{id}? The record is kept but can no longer be matched.',
      'req.table': 'Requests',
      'urgency.1': 'Low',
      'urgency.2': 'Normal',
      'urgency.3': 'Medium',
      'urgency.4': 'High',
      'urgency.5': 'Critical',

      'mat.title': 'Matching',
      'mat.run': 'Run matching',
      'mat.running': 'Running...',
      'mat.hint': 'Matching only proposes pairs. It does not reserve or deliver anything.',
      'mat.colMatch': 'Match',
      'mat.colDonation': 'Donation',
      'mat.colRequest': 'Request',
      'mat.colQuantity': 'Quantity',
      'mat.colWhy': 'Why',
      'mat.why': 'Show reason',
      'mat.empty': 'No matches yet. Register a donation and mark it received, approve a request, then run matching.',
      'mat.loading': 'Loading matches...',
      'mat.done': '{n} match(es) proposed.',
      'mat.none': 'No eligible donation and request pair was found.',
      'mat.table': 'Matches',

      'action.ACCEPTED': 'Accept',
      'action.RECEIVED': 'Confirm received',
      'action.AGGREGATED': 'Mark aggregated',
      'action.PACKED': 'Mark packed',
      'action.HANDED_OVER': 'Mark handed over',
      'action.DELIVERED': 'Mark delivered',
      'action.APPROVED': 'Approve',
      'action.REJECTED': 'Reject',

      'status.SUBMITTED': 'Submitted',
      'status.UNDER_REVIEW': 'Under review',
      'status.ACCEPTED': 'Accepted',
      'status.RECEIVED': 'Received',
      'status.AGGREGATED': 'Aggregated',
      'status.PACKED': 'Packed',
      'status.HANDED_OVER': 'Handed over',
      'status.DELIVERED': 'Delivered',
      'status.REJECTED': 'Rejected',
      'status.CANCELLED': 'Cancelled',
      'status.PENDING': 'Pending',
      'status.APPROVED': 'Approved',
      'status.PARTIALLY_FULFILLED': 'Partially fulfilled',
      'status.FULFILLED': 'Fulfilled',
      'status.PROPOSED': 'Proposed',
      'status.COMPLETED': 'Completed',
    },

    ar: {
      'site.name': 'سفرة لينك',
      'skip': 'انتقل إلى المحتوى الرئيسي',
      'nav.label': 'التنقل الرئيسي',
      'nav.dashboard': 'لوحة المعلومات',
      'nav.donations': 'التبرعات',
      'nav.requests': 'الطلبات',
      'nav.matching': 'المطابقة',
      'footer': 'سفرة لينك - نموذج جامعي ببيانات تجريبية فقط، وغير تابع لأي منظمة حقيقية.',
      'prefs.language': 'English',
      'prefs.languageLabel': 'تغيير اللغة إلى الإنجليزية',
      'prefs.dark': 'الوضع الداكن',
      'prefs.light': 'الوضع الفاتح',

      'common.loading': 'جارٍ التحميل...',
      'common.tryAgain': 'حاول مرة أخرى',
      'common.close': 'إغلاق',
      'common.edit': 'تعديل',
      'common.cancel': 'إلغاء',
      'common.saving': 'جارٍ الحفظ...',
      'common.updating': 'جارٍ التحديث...',
      'common.id': 'رقم',
      'common.status': 'الحالة',
      'common.actions': 'الإجراءات',
      'common.search': 'بحث',
      'common.anyOrg': 'أي منظمة',
      'common.other': 'أخرى...',
      'error.network': 'تعذّر الاتصال بخادم سفرة لينك. شغّل الخادم (SofraLink / SofraLink.exe) ثم حاول مرة أخرى.',
      'error.unexpected': 'أرسل الخادم ردّاً غير متوقع.',
      'error.generic': 'حدث خطأ ما. حاول مرة أخرى.',

      'dash.title': 'مرحباً بك في سفرة لينك',
      'dash.subtitle': 'نربط تبرعات الطعام بالمنظمات التي تحتاج إليها.',
      'dash.iDonate': 'أريد التبرع',
      'dash.weNeed': 'نحتاج طعاماً',
      'dash.donations': 'التبرعات',
      'dash.donationsSub': '{received} تم استلامها، {accepted} مقبولة، {rejected} مرفوضة',
      'dash.available': 'الطعام المتاح',
      'dash.availableSub': 'في التبرعات غير المرفوضة وغير الملغاة',
      'dash.pending': 'طلبات قيد الانتظار',
      'dash.pendingSub': '{total} طلب إجمالاً، {fulfilled} مكتمل',
      'dash.matches': 'المطابقات',
      'dash.matchesSub': '{proposed} مقترحة، {completed} منجزة، {allocated} كمية مخصصة',
      'dash.latest': 'آخر المطابقات',
      'dash.noMatches': 'لا توجد مطابقات بعد.',
      'dash.goMatching': 'الانتقال إلى المطابقة',
      'dash.loading': 'جارٍ تحميل لوحة المعلومات...',

      'don.title': 'التبرعات',
      'don.searchLabel': 'بحث في التبرعات',
      'don.searchPlaceholder': 'النوع أو المتبرع أو المنظمة أو الموقع',
      'don.add': 'إضافة تبرع',
      'don.formAdd': 'إضافة تبرع',
      'don.formEdit': 'تعديل التبرع رقم {id}',
      'don.donor': 'اسم المتبرع',
      'don.target': 'التبرع إلى',
      'don.targetAny': 'أي منظمة (تتم المطابقة تلقائياً)',
      'don.category': 'نوع الطعام',
      'don.categoryOther': 'اسم النوع',
      'don.quantity': 'الكمية',
      'don.unit': 'الوحدة',
      'don.expiry': 'تاريخ الانتهاء',
      'don.location': 'الموقع',
      'don.batch': 'رقم الدفعة (اختياري)',
      'don.confirm': 'أؤكد أن الطعام في عبوته الأصلية المغلقة وأنه غير قابل للتلف.',
      'don.save': 'حفظ التبرع',
      'don.saveChanges': 'حفظ التعديلات',
      'don.colDonor': 'المتبرع',
      'don.colCategory': 'النوع',
      'don.colQuantity': 'الكمية',
      'don.colExpiry': 'ينتهي في',
      'don.colFor': 'مخصص لـ',
      'don.batchLine': 'الدفعة: {batch}',
      'don.empty': 'لا توجد تبرعات بعد. استخدم «إضافة تبرع» لتسجيل أول تبرع.',
      'don.noResults': 'لا يوجد تبرع مطابق للبحث.',
      'don.loading': 'جارٍ تحميل التبرعات...',
      'don.created': 'تم تسجيل التبرع رقم {id}.',
      'don.updated': 'تم تحديث التبرع رقم {id}.',
      'don.statusNow': 'أصبحت حالة التبرع رقم {id}: {status}.',
      'don.cancelled': 'تم إلغاء التبرع رقم {id}.',
      'don.confirmCancel': 'هل تريد إلغاء التبرع رقم {id}؟ سيبقى السجل لكن لن يمكن استخدامه.',
      'don.table': 'التبرعات',

      'req.title': 'الطلبات',
      'req.searchLabel': 'بحث في الطلبات',
      'req.searchPlaceholder': 'المنظمة أو النوع أو الموقع',
      'req.add': 'إضافة طلب',
      'req.formAdd': 'إضافة طلب',
      'req.formEdit': 'تعديل الطلب رقم {id}',
      'req.organization': 'المنظمة',
      'req.orgOther': 'اسم المنظمة',
      'req.category': 'نوع الطعام',
      'req.categoryOther': 'اسم النوع',
      'req.quantity': 'الكمية المطلوبة',
      'req.unit': 'الوحدة',
      'req.urgency': 'درجة الاستعجال',
      'req.neededBy': 'مطلوب قبل',
      'req.location': 'الموقع',
      'req.save': 'حفظ الطلب',
      'req.saveChanges': 'حفظ التعديلات',
      'req.colOrganization': 'المنظمة',
      'req.colCategory': 'النوع',
      'req.colQuantity': 'المتبقي / المطلوب',
      'req.colUrgency': 'الاستعجال',
      'req.colNeededBy': 'مطلوب قبل',
      'req.empty': 'لا توجد طلبات بعد. استخدم «إضافة طلب» لتسجيل أول طلب.',
      'req.noResults': 'لا يوجد طلب مطابق للبحث.',
      'req.loading': 'جارٍ تحميل الطلبات...',
      'req.created': 'تم تسجيل الطلب رقم {id}.',
      'req.updated': 'تم تحديث الطلب رقم {id}.',
      'req.statusNow': 'أصبحت حالة الطلب رقم {id}: {status}.',
      'req.cancelled': 'تم إلغاء الطلب رقم {id}.',
      'req.confirmCancel': 'هل تريد إلغاء الطلب رقم {id}؟ سيبقى السجل لكن لن تتم مطابقته.',
      'req.table': 'الطلبات',
      'urgency.1': 'منخفضة',
      'urgency.2': 'عادية',
      'urgency.3': 'متوسطة',
      'urgency.4': 'عالية',
      'urgency.5': 'حرجة',

      'mat.title': 'المطابقة',
      'mat.run': 'تشغيل المطابقة',
      'mat.running': 'جارٍ التشغيل...',
      'mat.hint': 'المطابقة تقترح الأزواج فقط، ولا تحجز أو تسلّم أي شيء.',
      'mat.colMatch': 'المطابقة',
      'mat.colDonation': 'التبرع',
      'mat.colRequest': 'الطلب',
      'mat.colQuantity': 'الكمية',
      'mat.colWhy': 'السبب',
      'mat.why': 'عرض السبب',
      'mat.empty': 'لا توجد مطابقات بعد. سجّل تبرعاً وأكّد استلامه، ووافق على طلب، ثم شغّل المطابقة.',
      'mat.loading': 'جارٍ تحميل المطابقات...',
      'mat.done': 'تم اقتراح {n} مطابقة.',
      'mat.none': 'لم يتم العثور على تبرع وطلب مناسبين.',
      'mat.table': 'المطابقات',

      'action.ACCEPTED': 'قبول',
      'action.RECEIVED': 'تأكيد الاستلام',
      'action.AGGREGATED': 'تعيين: تم التجميع',
      'action.PACKED': 'تعيين: تمت التعبئة',
      'action.HANDED_OVER': 'تعيين: تم التسليم',
      'action.DELIVERED': 'تعيين: تم التوصيل',
      'action.APPROVED': 'موافقة',
      'action.REJECTED': 'رفض',

      'status.SUBMITTED': 'تم التقديم',
      'status.UNDER_REVIEW': 'قيد المراجعة',
      'status.ACCEPTED': 'مقبول',
      'status.RECEIVED': 'تم الاستلام',
      'status.AGGREGATED': 'تم التجميع',
      'status.PACKED': 'تمت التعبئة',
      'status.HANDED_OVER': 'تم التسليم',
      'status.DELIVERED': 'تم التوصيل',
      'status.REJECTED': 'مرفوض',
      'status.CANCELLED': 'ملغى',
      'status.PENDING': 'قيد الانتظار',
      'status.APPROVED': 'موافق عليه',
      'status.PARTIALLY_FULFILLED': 'مكتمل جزئياً',
      'status.FULFILLED': 'مكتمل',
      'status.PROPOSED': 'مقترح',
      'status.COMPLETED': 'منجز',
    },
  };

  const FIELD_AR = {
    donorName: 'اسم المتبرع', category: 'نوع الطعام', unit: 'الوحدة', location: 'الموقع',
    organizationName: 'اسم المنظمة', totalQuantity: 'الكمية', requestedQuantity: 'الكمية المطلوبة',
    expiryDate: 'تاريخ الانتهاء', neededByDate: 'تاريخ الحاجة', urgencyLevel: 'درجة الاستعجال',
  };

  // Server messages are English; these rules give the common ones an Arabic text. Unknown ones stay as sent.
  const arabicRules = [
    [/^(\w+) must not be empty\.$/, (m) => 'الحقل «' + (FIELD_AR[m[1]] || m[1]) + '» مطلوب.'],
    [/^(totalQuantity|requestedQuantity) must be (greater than zero|a positive integer)\.$/, () => 'الكمية يجب أن تكون أكبر من صفر.'],
    [/^(totalQuantity|requestedQuantity|availableQuantity) must not be negative\.$/, () => 'الكمية لا يمكن أن تكون سالبة.'],
    [/^availableQuantity must (be between zero and totalQuantity|not exceed totalQuantity)\.$/, () => 'الكمية المتاحة يجب أن تكون بين صفر والكمية الكلية.'],
    [/^remainingQuantity must be between zero and requestedQuantity\.$/, () => 'الكمية المتبقية يجب أن تكون بين صفر والكمية المطلوبة.'],
    [/^expiryDate must be a valid .* date\.$/, () => 'تاريخ الانتهاء غير صالح.'],
    [/^expiryDate must not be in the past\.$/, () => 'تاريخ الانتهاء لا يمكن أن يكون في الماضي.'],
    [/^neededByDate must be a valid .* date\.$/, () => 'تاريخ الحاجة غير صالح.'],
    [/^urgencyLevel must be between 1 and 5\.$/, () => 'درجة الاستعجال يجب أن تكون من 1 إلى 5.'],
    [/^Donation must be sealed\.$/, () => 'يجب أن يكون الطعام في عبوته الأصلية المغلقة.'],
    [/^Donation must be non-perishable\.$/, () => 'يجب أن يكون الطعام غير قابل للتلف.'],
    [/^Donation not found\.$/, () => 'التبرع غير موجود.'],
    [/^Request not found/, () => 'الطلب غير موجود.'],
    [/^Donation id already exists\.$/, () => 'رقم التبرع موجود بالفعل.'],
    [/^Donation is .* and cannot be (updated|cancelled)\.$/, () => 'لا يمكن تعديل أو إلغاء تبرع تم تسليمه أو إلغاؤه أو رفضه.'],
    [/^Donation is .* (status cannot change|cannot be allocated from)\.$/, () => 'لا يمكن تغيير حالة تبرع تم تسليمه أو إلغاؤه أو رفضه.'],
    [/^Status change (\w+) -> (\w+) is not allowed\.$/, (m) => 'لا يمكن تغيير الحالة من «' + status(m[1]) + '» إلى «' + status(m[2]) + '».'],
    [/^Status change not allowed/, () => 'تغيير الحالة غير مسموح به.'],
    [/^Cannot (update|cancel) a request in status/, () => 'لا يمكن تعديل أو إلغاء الطلب في حالته الحالية.'],
    [/^Cannot allocate to a request/, () => 'لا يمكن تخصيص كمية لطلب في حالته الحالية.'],
    [/^Cannot change unit after quantity has been allocated\.$/, () => 'لا يمكن تغيير الوحدة بعد تخصيص كمية.'],
    [/^Fulfilled and PartiallyFulfilled are set only/, () => 'حالتا «مكتمل» و«مكتمل جزئياً» تُحدَّدان تلقائياً عند التخصيص فقط.'],
    [/^Request body must be a valid JSON object\.$/, () => 'البيانات المرسلة غير صالحة.'],
    [/^'\w+' (must be|is)/, () => 'إحدى القيم المُدخلة غير صحيحة.'],
    [/^Change was applied in memory but saving failed/, () => 'تم التغيير لكن تعذّر حفظه على القرص.'],
    [/^Route not found\.$/, () => 'العنوان المطلوب غير موجود.'],
    [/^Internal server error$|^Request failed/, () => 'حدث خطأ في الخادم. حاول مرة أخرى.'],
  ];

  let lang = 'en';
  const listeners = [];

  function detect() {
    try {
      const saved = global.localStorage.getItem(STORAGE_KEY);
      if (saved === 'en' || saved === 'ar') return saved;
    } catch (e) { /* storage may be blocked */ }
    return (global.navigator.language || '').toLowerCase().indexOf('ar') === 0 ? 'ar' : 'en';
  }

  function t(key, params) {
    let text = (dictionary[lang] && dictionary[lang][key]);
    if (text === undefined) text = dictionary.en[key];
    if (text === undefined) text = key;
    if (params) text = text.replace(/\{(\w+)\}/g, (match, name) => (params[name] === undefined ? match : String(params[name])));
    return text;
  }

  function status(value) {
    const key = 'status.' + value;
    return dictionary.en[key] === undefined ? String(value) : t(key);
  }

  function serverMessage(message) {
    const text = String(message);
    if (lang !== 'ar') return text;
    for (let i = 0; i < arabicRules.length; i++) {
      const match = text.match(arabicRules[i][0]);
      if (match) return arabicRules[i][1](match);
    }
    return text;
  }

  // "Proposed 30 kg of Rice from donation #1 (expires ...) to request #2 (urgency 5, needed by ...). ..." in Arabic.
  function explanation(text, catalog) {
    if (lang !== 'ar') return text;
    const m = String(text).match(/^Proposed (\d+) (\S+) of (.+?) from donation #(\d+) \(expires ([\d-]+)\) to request #(\d+) \(urgency (\d)(?:, needed by ([\d-]*))?\)\./);
    if (!m) return text;
    const unit = catalog ? catalog.unitLabel(m[2]) : m[2];
    const category = catalog ? catalog.categoryLabel(m[3]) : m[3];
    let out = 'اقتراح ' + m[1] + ' ' + unit + ' من «' + category + '» من التبرع رقم ' + m[4] + ' (ينتهي في ' + m[5] + ') إلى الطلب رقم ' + m[6] +
      ' (درجة الاستعجال ' + m[7] + (m[8] ? '، مطلوب قبل ' + m[8] : '') + '). الفئة والوحدة متطابقتان، ويُستخدم الأقرب انتهاءً أولاً ويُخدَم الأكثر استعجالاً أولاً.';
    if (/The donor chose this organization\./.test(text)) out += ' المتبرع اختار هذه المنظمة.';
    return out;
  }

  function apply(root) {
    const scope = root || global.document;
    scope.querySelectorAll('[data-i18n]').forEach((node) => { node.textContent = t(node.getAttribute('data-i18n')); });
    ['placeholder', 'aria-label', 'title'].forEach((attribute) => {
      scope.querySelectorAll('[data-i18n-' + attribute + ']').forEach((node) => {
        node.setAttribute(attribute, t(node.getAttribute('data-i18n-' + attribute)));
      });
    });
    if (global.document.title !== undefined && global.document.documentElement.hasAttribute('data-title-key')) {
      global.document.title = t(global.document.documentElement.getAttribute('data-title-key')) + ' - ' + t('site.name');
    }
  }

  function setLang(next, silent) {
    lang = next === 'ar' ? 'ar' : 'en';
    try { global.localStorage.setItem(STORAGE_KEY, lang); } catch (e) { /* ignore */ }
    const root = global.document.documentElement;
    root.setAttribute('lang', lang);
    root.setAttribute('dir', lang === 'ar' ? 'rtl' : 'ltr');
    if (global.document.body) apply();
    if (!silent) listeners.forEach((fn) => fn(lang));
  }

  function onChange(fn) { listeners.push(fn); }

  lang = detect();
  global.document.documentElement.setAttribute('lang', lang);
  global.document.documentElement.setAttribute('dir', lang === 'ar' ? 'rtl' : 'ltr');
  global.document.addEventListener('DOMContentLoaded', () => apply());

  global.SofraI18n = {
    t, status, serverMessage, explanation, apply, setLang, onChange,
    get lang() { return lang; },
    get isRtl() { return lang === 'ar'; },
  };
})(window);
