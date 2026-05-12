<div align="center">

# Lattice

**دراسة تعليمية لمُخصِّص ذاكرة يعتمد على قائمة الكتل الحرة في C11 — وليس برنامجًا جاهزًا للإنتاج.**

<p>
  <img alt="C11" src="https://img.shields.io/badge/C-C11-00599c?style=for-the-badge&logo=c&logoColor=white&labelColor=1b1f27">
  <img alt="CI" src="https://github.com/Sifr-Dev/Lattice/actions/workflows/ci.yml/badge.svg">
  <img alt="License MIT" src="https://img.shields.io/badge/LICENSE-MIT-2ea043?style=for-the-badge&labelColor=1b1f27">
</p>

[English](README.md) | **العربية**

</div>

<div dir="rtl">

## نظرة عامة

Lattice مُخصِّص ذاكرة تعليمي من عائلة `malloc`: يبني كومة فوق `sbrk(2)` ويحتفظ
بقائمة كتل حرة مرتّبة حسب العنوان، مع دمج ثنائي الاتجاه للكتل المتجاورة،
ومحاذاة إلى حد `max_align_t`، وفحوص ثوابت (invariants) للكومة كاملة، وكشف تلف
البيانات (corruption) عبر عمليات فرعية تنتهي بـ `SIGABRT` عند الخطأ.

الهدف ليس منافسة مُخصِّص المكتبة القياسية، بل جعل قواعد المُخصِّص الداخلية
صريحة وقابلة للاختبار: كيف تُقسَّم الكتلة، ومتى تُدمج، وكيف يُكتشف المؤشر
الداخلي أو المكرَّر، وما الذي تفعله المدقّقات (sanitizers) عند تجاوز الحدود.

> تُثبَّت المكتبة باسم `liblattice.a` خلف الترويسة العامة `lattice.h`، ونقاط
> التخصيص هي `lattice_malloc` و`lattice_free` و`lattice_calloc`
> و`lattice_realloc`.

المستودع: `Sifr-Dev/Lattice` — والاسم البرمجي للحزمة هو `lattice`.

## ما هي وما ليست

- **هي**: تطبيق مرجعي صغير لخوارزمية first-fit مع تقسيم الكتل، وقائمة حرة
  مرتبة بالعنوان، وأدوات تحقّق يمكن تشغيلها في CI.
- **ليست**: بديلًا مباشرًا عن `malloc` في المكتبة القياسية، ولا طبقة تصلح
  للإنتاج، ولا مكتبة ذات ABI مستقر.

الواجهة البرمجية والتخطيط في مرحلة `0.x`؛ ولا يُوعَد بأي استقرار ثنائي.

## القدرات الحالية

- **تخصيص first-fit مع تقسيم الكتل، ودمج في الاتجاهين، وتوسيع `realloc` داخل
  كتلة حرة تالية.**
  الدليل: `src/malloc.c`؛ ويشغّل `make CC=gcc test` مجموعة الاختبارات.
- **كتل محاذاة وتتبّع للحجم المطلوب بدقة**، مع فحوص تجاوز سعوي ومسارات فشل
  `ENOMEM` و`ENOTSUP`.
  الدليل: `src/malloc.c` و`src/lattice.h` و`build/test_malloc`.
- **فحوص ثوابت خام ومتزامنة** على الكومة كاملة.
  الدليل: `src/test_invariants.c` و`build/test_invariants`.
- **نموذج تفاضلي عشوائي حتمي** يقارن مع نموذج مرجعي عبر ثلاثة بذور و12,000
  عملية لكل بذرة.
  الدليل: `src/test_model.c` و`build/test_model`.
- **اختبار ضغط تزامني**: ثمانية خيوط × 5,000 عملية حتمية، مع خيط يراقب
  الثوابت العامة باستمرار.
  الدليل: `src/test_threads.c` و`build/test_threads`.
- **عمليات فرعية للتلف** تتطلب `SIGABRT` في حالات: التحرير المزدوج، و`realloc`
  بعد التحرير، والمؤشر الداخلي أو الغريب، و`magic` خاطئ، وحجم خاطئ، ووصلة
  تالية خاطئة، وحجم مطلوب خاطئ، وتلف أثناء التخصيص.
  الدليل: `src/test_corruption.c` و`build/test_corruption`.
- **مكتبة ثابتة وهدف تثبيت**، مع فحص لمستهلك خارجي بعد التثبيت.
  الدليل: `make` يبني `build/liblattice.a`؛ و`tests/install-check.sh`.
- **أهداف مدقّقات**: AddressSanitizer وUndefinedBehaviorSanitizer
  وThreadSanitizer الاختياري.
  الدليل: `make asan` و`make ubsan` و`make tsan` في `Makefile`.

## المتطلبات

- مُصرِّف يدعم C11 (اختُبر بـ GCC 16.2.1 وClang 23.1.5).
- POSIX threads، و`fork`/`waitpid` لاختبارات التلف.
- GNU Make، وأداة `ar` و`ranlib` لبناء المكتبة الثابتة.
- نظام شبيه بـ POSIX؛ لا يوجد مسار Windows أصلي، و`sbrk` هو أساس الكومة.

## التثبيت

استنساخ وبناء:

</div>

```sh
git clone https://github.com/Sifr-Dev/Lattice.git
cd Lattice
make clean
make CC=gcc all
```

<div dir="rtl">

`make all` (وهو الهدف الافتراضي) ينتج:

</div>

```text
build/liblattice.a          المكتبة الثابتة
build/test_malloc           اختبارات الوحدة والواجهة
build/test_invariants       فحوص الثوابت
build/test_model            النموذج التفاضلي
build/test_threads          اختبار التزامن
build/test_corruption       حالات التلف
build/stress_test           اختبار ضغط حتمي
```

<div dir="rtl">

تثبيت المكتبة والترويسة والترخيص:

</div>

```sh
make DESTDIR=/tmp/lattice-package PREFIX=/usr install
sh tests/install-check.sh
```

<div dir="rtl">

المسارات الافتراضية عند عدم تمرير `PREFIX`: `/usr/local/lib/liblattice.a`
و`/usr/local/include/lattice.h` و`/usr/local/share/licenses/lattice/LICENSE`.
لإزالة ما ثُبِّت:

</div>

```sh
make uninstall
```

<div dir="rtl">

## البدء السريع

</div>

```sh
git clone https://github.com/Sifr-Dev/Lattice.git
cd Lattice
make clean
make CC=gcc test
make CC=gcc sanitize
```

<div dir="rtl">

ربط المكتبة بمستهلك خارجي بعد التثبيت في مسار مخصص:

</div>

```sh
cc -std=c11 -I/tmp/lattice-package/usr/include \
   consumer.c /tmp/lattice-package/usr/lib/liblattice.a -pthread -o consumer
```

<div dir="rtl">

`-pthread` مطلوب لأن المكتبة تستخدم `pthread_mutex_t` داخليًا.

## الاستخدام

</div>

```c
#include <lattice.h>

int main(void)
{
    char *buffer = lattice_malloc(64);
    if (buffer == NULL) {
        return 1;
    }

    char *grown = lattice_realloc(buffer, 256);
    if (grown == NULL) {
        lattice_free(buffer);
        return 1;
    }

    lattice_free(grown);
    return 0;
}
```

<div dir="rtl">

### واجهة `lattice.h`

| الرمز | السلوك |
|---|---|
| `lattice_malloc(size_t)` | يعيد مؤشرًا إلى حمولة بحجم `size` على الأقل، أو `NULL`. الحجم صفر يعيد `NULL` عمدًا. |
| `lattice_free(void *)` | يحرّر كتلة مخصَّصة سابقًا ويعيدها إلى القائمة الحرة. المؤشر `NULL` لا يفعل شيئًا. |
| `lattice_calloc(count, size)` | يتحقق من تجاوز الضرب ثم يخصّص ويصفّر. أي فشل يعيد `NULL`. |
| `lattice_realloc(void *, size_t)` | يوسّع داخل الكتلة أو يستوعب كتلة حرة تالية أو ينقل البيانات إلى كتلة أكبر. `NULL` + حجم يعني تخصيصًا جديدًا، وحجم صفر يحرّر ويعيد `NULL`. |
| `print_heap(void)` | يطبع وصفًا نصيًا للكومة؛ أداة تشخيص. |
| `debug_validate_heap(void)` | فحص متزامن للثوابت؛ `0` صالح و`-1` غير صالح. |
| `debug_heap_head(void)` / `debug_heap_base(void)` | عرض خام غير متزامن، للاستخدام في تشخيص أحادي الخيط أثناء السكون فقط. |

ملاحظات دلالية مقصودة:

- `lattice_malloc(0)` يعيد `NULL` ولا يخصص كتلة صفرية.
- الفشل في التخصيص يعيّن `errno` إلى `ENOMEM` عند تجاوز الحساب أو فشل `sbrk`.
- إذا حرّك طرف برنامج آخر (`sbrk`) مؤشر نهاية الكومة بحيث لا تبقى الكتلة الجديدة
  ملاصقة، يعيد المُخصِّص `NULL` ويضبط `errno = ENOTSUP` بدل ربط جوار زائف.
- كشف التلف يوقف العملية عبر `abort()`؛ لا توجد محاولة تعافٍ.

## المعمارية

</div>

```text
src/malloc.c           تنفيذ المُخصِّص وواجهة lattice_* العامة
src/lattice.h          الترويسة العامة المثبَّتة
src/test_malloc.c      اختبارات الوحدة ودلالات الواجهة
src/test_invariants.c  فحوص الكومة الخام والمتزامنة
src/test_model.c       النموذج التفاضلي العشوائي
src/test_threads.c     ضغط التزامن ومراقب الثوابت
src/test_corruption.c  حالات التلف في عمليات فرعية
src/stress_test.c      ضغط حتمي على 1,000 كتلة
tests/install-check.sh فحص الترويسة والمكتبة بعد التثبيت
Makefile               البناء والاختبار والمدقّقات والتثبيت والإزالة
```

<div dir="rtl">

### البنية الداخلية

- كل كتلة تبدأ بترويسة `header_t` تحتوي `size` (الحجم الكلي شاملًا الترويسة)،
  و`requested` (الحجم المطلوب، صفر للكتلة الحرة)، و`next` (الكتلة التالية
  الفيزيائية)، و`magic` للتمييز بين الحرة والمستخدمة.
- الحجم الكلي يُقرَّب إلى مضاعفات `_Alignof(max_align_t)`، ويُفرض حد أدنى
  `MIN_BLOCK_SIZE` حتى تبقى الكتلة قابلة للاستخدام بعد التحرير.
- القائمة الحرة مرتبة حسب العنوان وتغطي `[heap_base, heap_end)` بالكامل، ما
  يجعل الدمج مع الجار السابق واللاحق مباشرًا.
- قفل عام واحد (`global_malloc_lock`) يحمي كل بيانات القائمة والكومة؛ لذلك
  التخصيص والتحرير لا يتوسّعان أفقيًا.
- `sbrk` حالة على مستوى العملية؛ لا يجوز خلط هذا المُخصِّص مع مُخصِّص آخر أو
  وقت تشغيل يحرّك طرف البرنامج.

## البناء والاختبار

</div>

```sh
make clean
make CC=gcc all
make CC=gcc test
make CC=gcc asan
make CC=gcc ubsan
make CC=gcc sanitize
make CC=clang all
make CC=clang test
make CC=clang sanitize
```

<div dir="rtl">

أهداف فردية مفيدة:

</div>

```sh
make stress
make invariant
make tsan
```

```text
make stress       build/stress_test فقط
make invariant    build/test_invariants فقط
make tsan         يتطلب دعم ThreadSanitizer على المنصة
```

<div dir="rtl">

### نتائج التحقق

شغّلت على جهازي (Linux x86-64، 7.3.6-zen1، GCC 16.2.1):

</div>

```text
$ make clean && make CC=gcc test
==> build/test_malloc          نجاح
==> build/test_invariants      نجاح
==> build/test_model           نجاح (3 بذور × 12,000 عملية)
==> build/test_threads         نجاح (8 خيوط × 5,000 عملية)
==> build/test_corruption      نجاح (9 حالات تتطلب SIGABRT)
==> build/stress_test          نجاح (1,000 كتلة)

$ make CC=gcc sanitize         نجاح (ASan مع فحص التسريب + UBSan)
$ sh tests/install-check.sh    نجاح
```

<div dir="rtl">

نجح بناء واختبار Clang أيضًا في جولة سابقة (Clang 23.1.5)، ولم يُشغَّل
ThreadSanitizer في هذه الجولة. وخريطة كل بند مقابل شيفرته واختباره، والبنية، في
[docs/ENGINEERING.md](docs/ENGINEERING.md) (بالإنجليزية)، وبناء أدوات التعقيم
والتثبيت في [docs/BUILDING.md](docs/BUILDING.md).

## الأداء

لا توجد قياسات أداء منشورة. التخصيص والتحرير بترتيب O(عدد الكتل)، والمشروع
لا يقدّم أي وعد بإنتاجية عالية ولا يستهدف العمل على الأداء.

## القيود

- قفل عام واحد؛ التوسّع مع الخيوط ضعيف، والتكلفة خطية في عدد الكتل.
- الكومة لا تُعاد أبدًا إلى نظام التشغيل.
- `sbrk` يغيّر حالة العملية كاملة، فلا تخلط المُخصِّص مع مُخصِّص آخر.
- فحوص الترويسة أدوات تصحيح بأفضل جهد، وليست حدًا أمنيًا. قد تفلت مؤشرات
  داخلية محاذاة أو تلف معقول للترويسة.
- التلف المكتشف يوقف العملية فورًا ولا يمكن التعافي منه.
- ليس آمنًا لإشارات غير متزامنة، ولا آمنًا بعد `fork` في عملية متعددة
  الخيوط، ولا آمنًا ضد الإلغاء.
- لا ترميز محصَّن لبيانات القائمة الحرة، ولا صفحات حماية، ولا حجر صحي، ولا
  حماية من الاستخدام بعد التحرير.
- دلالات الحجم صفر والمؤشر غير الصالح مقصودة وقد تختلف عن بعض مكتبات libc.
- واجهة التطوير والتخطيط في `0.x`، ولا يُضمن استقرار ثنائي.

## ما لا يفعله

لا يقدّم Lattice أوعية لكل خيط أو تصنيفات أحجام، ولا صفحات حماية أو حجرًا
صحيًا، ولا يعيد الكومة إلى نظام التشغيل، ولا قياسًا قابلًا للتكرار مقابل
مُخصِّص النظام، ولا ABI مستقرًا يتجاوز الواجهة التعليمية.

## استكشاف الأخطاء

**ظهور رسالة `lattice: ...` ثم إنهاء العملية.** هذا مسار مقصود في
`corruption_abort`: الفحص اكتشف تلفًا أو استخدامًا غير صالح (تحرير مزدوج،
مؤشر غريب، `magic` خاطئ…). شغّل الحالة تحت AddressSanitizer أو جمع core dump
لمعرفة موضع الكتابة الأولى.

**`lattice_malloc` يعيد `NULL` مع `errno = ENOTSUP`.** طرف البرنامج تحرّك من
جهة أخرى فلم تعد الكتلة الجديدة ملاصقة لنهاية الكومة. لا تخلط المُخصِّص مع
`malloc` النظام أو مع مكتبة تحرّك `sbrk`.

**`lattice_malloc` يعيد `NULL` مع `errno = ENOMEM`.** الحجم قريب من حدود
`SIZE_MAX` ففشل الحساب السعوي. أما فشل `sbrk` نفسه فيعيد `NULL` دون أن يضبط
`errno` بالضرورة؛ افحص الموضع الذي نفد فيه التوسيع.

**`malloc(0)` يعيد `NULL`.** سلوك مقصود وليس عطلًا؛ لا تبنِ على أن الحجم صفر
يعيد مؤشرًا فريدًا.

**فشل البناء عند تبديل المُصرِّف.** بدّل بعد `make clean`، لأن الكائنات
المبنية بـ GCC لا تُخلط مع كائنات Clang.

**`-Werror` يوقف البناء على تحذير محوّل.** الأعلام مقصودة ومشدَّدة
(`-Wconversion` و`-Wsign-conversion` وغيرهما)؛ صحّح النوع بدل إضعاف الأعلام.

**`make tsan` يفشل على منصة لا تدعم ThreadSanitizer.** الهدف اختياري؛
استخدم `make asan` و`make ubsan` كحد أدنى.

**المستهلك لا يجد الرموز عند الربط.** أضف `-pthread` ومرّر `liblattice.a`
صراحةً، وتأكد من تطابق `PREFIX`/`DESTDIR` مع مسار `-I` ومسار المكتبة.

## روابط

- [README بالإنجليزية](README.md)
- [الترخيص MIT](LICENSE)

## الترخيص

MIT؛ راجع [LICENSE](LICENSE).


</div>
