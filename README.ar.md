<p align="center"><img src="assets/brand/product.svg" alt="Lattice" width="64" height="64"></p>

<div align="center">

# Lattice

**دراسة لمُخصِّص ذاكرة بقائمة كتل حرة في C11. ليست برمجيات إنتاج.**

<p>
  <img alt="C11" src="https://img.shields.io/badge/C-C11-00599c?style=for-the-badge&logo=c&logoColor=white&labelColor=1b1f27">
  <img alt="CI" src="https://github.com/Sifr-Dev/Lattice/actions/workflows/ci.yml/badge.svg">
  <img alt="License MIT" src="https://img.shields.io/badge/LICENSE-MIT-2ea043?style=for-the-badge&labelColor=1b1f27">
</p>

[English](README.md) | **العربية**

</div>

<div dir="rtl">

## ما هي

Lattice تطبيق تعليمي لعائلة `malloc`. يدير كومة متصلة فوق `sbrk(2)`، ويضع كل كتلة في قائمة واحدة مرتبة حسب العنوان، ويخصّص بأسلوب first-fit، ويقسّم الكتلة إذا كان الباقي كبيرًا بما يكفي ليصبح كتلة مستقلة، ويدمج الجارين عند التحرير، ويجعل `realloc` يقلّص في المكان أو يتوسّع داخل كتلة حرة تالية أو ينقل الحمولة.

الفكرة هي الوضوح. ترويسة الكتلة وترتيب القائمة وقاعدة التقسيم وقاعدة الدمج وشروط التحقق كلها في ملف C صغير واحد، مع اختبارات تمارسها. لا يستبدل المُخصِّص `malloc` في libc، ولا يدّعي أنه بديل عنها.

اقرأه إذا أردت معرفة كيف يُبنى مُخصِّص من عائلة `malloc`، وكيف تُعالَج المحاذاة والتجاوز السعوي، وكيف يُكشف تلف البيانات، وما تفعله أدوات التعقيم بكومة ليست كومة libc. هو دراسة: يفضّل الشيفرة الواضحة والثوابت القابلة للاختبار على الإنتاجية والكثافة والتحصين.

## الواجهة

الترويسة العامة هي `src/lattice.h`، والمكتبة هي `liblattice.a`.

| الرمز | السلوك |
|---|---|
| `void *lattice_malloc(size_t size)` | يعيد حمولة لا تقل عن `size` بايت، أو `NULL`. الحجم صفر يعيد `NULL`. تجاوز الحساب يعيد `NULL` مع `errno = ENOMEM`. |
| `void lattice_free(void *pointer)` | يعيد الكتلة إلى القائمة الحرة ويدمجها مع الجارين. المؤشر `NULL` لا يفعل شيئًا. المؤشر غير الصالح يوقف العملية. |
| `void *lattice_calloc(size_t count, size_t size)` | يفحص حاصل الضرب، ثم يخصّص ويصفّر الحمولة. يعيد `NULL` عند التجاوز أو فشل التخصيص. |
| `void *lattice_realloc(void *pointer, size_t new_size)` | يقلّص في المكان، أو يتوسّع داخل كتلة حرة تالية، أو يخصّص وينسخ. المؤشر `NULL` يعني تخصيصًا جديدًا. الحجم صفر يحرّر ويعيد `NULL`. |
| `void print_heap(void)` | يطبع وصفًا نصيًا للكومة. أداة تشخيص فقط. |
| `int debug_validate_heap(void)` | فحص متزامن لثوابت الكومة كاملة. يعيد `0` إذا كانت صالحة و`-1` إذا لم تكن. |
| `void *debug_heap_head(void)` | مؤشر خام إلى أول كتلة. يُستخدم فقط في تشخيص أحادي الخيط أثناء السكون. |
| `void *debug_heap_base(void)` | مؤشر خام إلى قاعدة الكومة. القيد نفسه. |

البنية `header_t` مكشوفة للتعليم ولاختبارات التلف، وليست ABI مستقرًا. يحتفظ كل بلوك مستخدم بالحجم المطلوب بدقة، ويحمل كل بلوك حر قيمة magic الحرة، وهذا ما يجعل الكشف المباشر عن التحرير المزدوج ممكنًا.

## البناء

</div>

```sh
git clone https://github.com/Sifr-Dev/Lattice.git
cd Lattice
make clean
make CC=gcc all
make CC=gcc test
```

<div dir="rtl">

على هذا الجهاز (GCC 16.2.1، Linux x86-64) نجحت جميع برامج الاختبار السبعة. تحتوي المجموعة على 32 حالة مسمّاة: 31 حالة تتحقق من سلوك يجب أن يثبت، وحالة واحدة تسجّل حدًّا معروفًا في التحرير القديم. ينفّذ اختبار `test_adversarial` وحده 7,222 فحصًا ضمن 10 حالات. التفاصيل في [docs/verification.md](docs/verification.md).

تنجح إصدارات AddressSanitizer وUndefinedBehaviorSanitizer على المجموعة كاملة مع GCC 16.2.1 وClang 23.1.5، ولم تُصدر أي أداة تعقيم تشخيصًا. يتخطى AddressSanitizer حالة استنفاد مساحة العنوان لأن `RLIMIT_AS` يتعارض مع تخطيط الظل الخاص به، وتعمل الحالة في البناء العادي وبناء UBSan. لم يُشغَّل ThreadSanitizer.

## مثال

البرنامج `examples/demo.c` يخصّص ثلاث كتل، ويحرّر الأخيرتين، ثم يوسّع الأولى داخل المساحة المدموجة:

</div>

```c
#include "lattice.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

static header_t *header_for(void *pointer)
{
    void *address = (unsigned char *)pointer - sizeof(header_t);

    return address;
}

int main(void)
{
    char *first = lattice_malloc(64U);
    char *middle = lattice_malloc(128U);
    char *last = lattice_malloc(256U);
    char *grown;
    size_t middle_before;
    int payload_intact = 1;

    if (first == NULL || middle == NULL || last == NULL) {
        return 1;
    }
    memset(first, 'a', 64U);
    memset(middle, 'b', 128U);
    memset(last, 'c', 256U);
    printf("allocated 64, 128 and 256 byte payloads\n");

    middle_before = header_for(middle)->size;
    lattice_free(last);
    lattice_free(middle);
    printf("freed the 256 and 128 byte blocks; the middle block grew from "
           "%zu to %zu bytes\n",
           middle_before, header_for(middle)->size);

    grown = lattice_realloc(first, 512U);
    if (grown == NULL) {
        return 1;
    }
    for (size_t index = 0U; index < 64U; ++index) {
        if (grown[index] != 'a') {
            payload_intact = 0;
        }
    }
    printf("realloc 64 -> 512 %s, first 64 bytes intact: %s\n",
           grown == first ? "in place" : "moved",
           payload_intact ? "yes" : "no");
    printf("heap valid: %s\n",
           debug_validate_heap() == 0 ? "yes" : "no");

    lattice_free(grown);
    return payload_intact ? 0 : 1;
}
```

<div dir="rtl">

لبناء المثال وتشغيله:

</div>

```sh
make example
```

<div dir="rtl">

الخرج:

</div>

```text
allocated 64, 128 and 256 byte payloads
freed the 256 and 128 byte blocks; the middle block grew from 160 to 448 bytes
realloc 64 -> 512 in place, first 64 bytes intact: yes
heap valid: yes
```

<div dir="rtl">

## القياس مقابل libc

يُبنى الملف `src/bench.c` مرتين: مرة مع Lattice ومرة مع libc. الحمل العشوائي والبذرة نفسها في البنائين. يعمل كل حمل في خمس عمليات فرعية معزولة، والجدول يعرض الوسيط. الجهاز هو AMD Ryzen 7 7435HS بستة عشر معالجًا منطقيًا، وذاكرة 15 GiB، ونواة Linux 7.3.6-zen1، وglibc 2.44، وGCC 16.2.1.

| القياس | Lattice | libc |
|---|---:|---:|
| إنتاجية أزواج التخصيص والتحرير، 1,000,000 زوج، مجموعة من 256 كتلة | 0.736 مليون عملية/ث | 19.988 مليون عملية/ث |
| الحمولة الحية بعد الحمل المختلط | 11,283,015 بايت | 11,283,015 بايت |
| ذروة الكومة المحجوزة بعد الحمل المختلط | 13,081,008 بايت | 12,570,624 بايت |
| ذروة نسبة غير المستخدم من الكومة المحجوزة | 37.6 بالمئة | 35.7 بالمئة |
| الكومة المتبقية بعد تحرير الحمل المختلط | 13,081,008 بايت | 12,570,624 بايت |
| نمو RSS خلال 1,000,000 عملية تناوب | 32 كيلوبايت | 96 كيلوبايت |

ينجز libc أزواج تخصيص وتحرير في الثانية أكثر من Lattice بـ 27.2 مرة في هذا الحمل. كومة Lattice المحجوزة أكبر بنسبة 4.1 بالمئة بعد الحمل المختلط، وذروة نسبة غير المستخدم فيها أعلى بـ 1.9 نقطة مئوية. الحمولة الحية نفسها تتسع في المُخصِّصين.

تشمل نسبة غير المستخدم الترويسات وحشو المحاذاة والمساحة الحرة، وهي حد أعلى للتجزؤ الخارجي. الكومة المتبقية تساوي ذروة الكومة عند المُخصِّصين: لم يُعِد أي منهما ذاكرة الحمل المختلط إلى نظام التشغيل في هذا التشغيل. لا يستطيع Lattice إعادة الذاكرة بحكم التصميم. حلقة التناوب تحافظ على مجموعة ثابتة من 256 كتلة وتستقر عند المُخصِّصين، ونمو RSS المقاس صغير ولا يشير إلى تسريب.

تتغير الإنتاجية مع حمل الجهاز. أعاد تشغيل المجموعة نفسها تحت متوسط حمل 32.70 على 16 معالجًا منطقيًا قياس 0.488 مليون عملية/ث لـ Lattice و17.437 مليون عملية/ث لـ libc، ولم يتغير قياس الحمل المختلط ولا نمو RSS. يسجّل الجدول التشغيل الأخف حملًا.

الحمل والخرج الخام وحدود القياس في [docs/benchmarks.md](docs/benchmarks.md). هذا جهاز واحد وlibc واحدة وخيط واحد ومصرِّف واحد، وليس ادعاء أداء قابلًا للنقل.

## ما لا يفعله

- **لا يقدم أمانًا للخيوط يتجاوز قفلًا عامًا واحدًا.** كل نداء يتسلسل. لا توجد arenas لكل خيط، ولا ذاكرات محلية للخيط، ولا مسارات خالية من الأقفال.
- **لا يقدم arenas أو أصناف أحجام أو حزمًا (bins).** التخصيص first-fit فوق قائمة واحدة مرتبة حسب العنوان، بتكلفة O(عدد الكتل) لكل نداء.
- **لا يقدم تحصينًا.** لا صفحات حماية، ولا canaries، ولا مناطق حمراء، ولا ترميزًا للبيانات الوصفية، ولا حجرًا صحيًا، ولا كشفًا للاستخدام بعد التحرير، ولا مصادقة للمؤشرات. فحوص التلف أدوات تصحيح، وليست حدًا أمنيًا.
- **لا يعيد الذاكرة.** الكومة لا تتقلص، و`sbrk` حالة على مستوى العملية.
- **ليس بديلًا مباشرًا.** الرموز تبدأ بـ `lattice_`. لا يستبدل `malloc` في libc، ولا يتعايش مع مكوّن يحرّك طرف البرنامج.
- **لا يقدم واجهات محاذاة خاصة.** لا يوجد `aligned_alloc` أو `posix_memalign` أو `memalign` أو `malloc_usable_size`.
- **لا يضمن الأمان في الإشارات أو بعد fork أو عند الإلغاء.** ليس آمنًا داخل معالج إشارة، ولا في عملية فرعية بعد `fork` من عملية متعددة الخيوط، ولا في مسار تنظيف الإلغاء.
- **لا يضمن ABI مستقرًا.** الترويسة والتخطيط في مرحلة `0.x` ويمكن أن يتغيرا.

القائمة الكاملة في [docs/limits.md](docs/limits.md). تصميم المُخصِّص في [docs/architecture.md](docs/architecture.md)، وتعليمات البناء وأدوات التعقيم في [docs/BUILDING.md](docs/BUILDING.md).

النسخ العربية من هذه الصفحات في [docs/ar/](docs/ar/architecture.md).

<p align="center"><picture><source media="(prefers-color-scheme: light)" srcset="assets/brand/lockup-horizontal-light.svg"><img src="assets/brand/lockup-horizontal-dark.svg" alt="Sifr" width="240"></picture><br><sub><a href="https://sifr.is-a.dev/p/lattice/">Lattice</a> · part of <a href="https://sifr.is-a.dev">Sifr</a> · <a href="assets/brand/README.md">Brand assets</a></sub></p>

## الترخيص

MIT. راجع [LICENSE](LICENSE).

</div>
