<div dir="rtl" align="right">

# التحقق

[English](../verification.md) | **العربية**

يبني `Makefile` المجموعة، وتُشغَّل بـ `make test`. كل ملف تنفيذي يعيد قيمة غير صفرية عند الفشل ويطبع سطراً لكل حالة. نُفّذت الأوامر أدناه على الجهاز الموصوف في `docs/benchmarks.md`.

## جرد الاختبارات

| الملف التنفيذي | الحالات | ما يتحقق منه |
|---|---:|---|
| `build/test_malloc` | 7 | المحاذاة، والدمج في الاتجاهين، والأحجام الصفرية، والفائض، وتصفير calloc، وكل مسارات realloc، وانقطاع `sbrk` الخارجي، ودلالات القسمة وNULL/صفر |
| `build/test_invariants` | 1 | المرور الخام على القائمة والتحقق المتزامن من الثوابت بعد كل انتقال |
| `build/test_model` | 3 | نموذج تفاضلي عشوائي حتمي، ثلاث بذور، 12,000 عملية لكل بذرة |
| `build/test_threads` | 1 | ثمانية خيوط في 5,000 عملية حتمية، مع فحوص ثوابت عامة متصلة |
| `build/test_corruption` | 9 | اختبارات موت متفرّعة تشترط `SIGABRT` |
| `build/test_adversarial` | 10 | مسح تخصيص بحجم 512، والدمج مع الجارين، و600 حد قسمة، وإعادة تخصيص بالنمو والتقلص والنقل، ودلالات calloc وNULL، وفائض الحجم، وانهيار كومة ممتلئة، واستنفاد فضاء العنوان، وكشف التحرير المزدوج، وحد التحرير القديم |
| `build/stress_test` | 1 | 1,000 كتلة بإعادة استخدام حتمية وتحقق من الحمولة |

الإجمالي: 32 حالة مسمّاة ضمن سبعة ملفات تنفيذية. إحدى وثلاثون حالة تتحقق من سلوك يجب أن يثبت. والحالة العدائية العاشرة تسجّل حد التحرير القديم وتبلّغ `CONFIRMED undetected`؛ وهي خاصية موثّقة في التصميم، لا كشف.

ينفّذ الملف العدائي 7,222 فحصاً في البناء العادي وبناء UndefinedBehaviorSanitizer. وينفّذ بناء AddressSanitizer 7,219 لأن حالة الاستنفاد تُتجاوز.

## البناء العادي

```sh
make clean all test example build/bench_lattice build/bench_libc
```

النتيجة: خرجت ملفات الاختبار السبعة كلها بنجاح، وطبع المثال `heap valid: yes`، وبُني ملفا قياس الأداء بلا تحذيرات. المصرِّف GCC 16.2.1 مع مجموعة التحذيرات من `Makefile`، بما في ذلك `-Werror` و`-Wconversion` و`-Wsign-conversion`.

الخرج الأساسي:

```text
==> build/test_model
model seed=0x00000001 operations=12000: PASS
model seed=0xc0ffee11 operations=12000: PASS
model seed=0xdeadbeef operations=12000: PASS
==> build/test_threads
concurrency: 8 threads x 5000 deterministic operations: PASS
==> build/test_corruption
all explicit corruption tests passed
==> build/test_adversarial
7222 checks across 10 cases passed
==> build/stress_test
1000 blocks, deterministic reuse and payload verification: PASS
```

## AddressSanitizer

```sh
make CC=gcc asan
```

النتيجة: نجحت ملفات الاختبار السبعة تحت AddressSanitizer من GCC مع `detect_leaks=1:halt_on_error=1`. ولم يُطبع أي تشخيص من أداة التعقيم. وأبلغ التشغيل العدائي `address-space exhaustion: SKIP under sanitizers` لأن `RLIMIT_AS` يتعارض مع تعيين ظل أداة التعقيم.

```sh
make CC=clang sanitize
```

النتيجة: نجح بناءا AddressSanitizer وUndefinedBehaviorSanitizer من Clang 23.1.5 أيضاً. ولم يُطبع أي تشخيص.

## UndefinedBehaviorSanitizer

```sh
make CC=gcc ubsan
```

النتيجة: نجحت ملفات الاختبار السبعة تحت UndefinedBehaviorSanitizer من GCC مع `halt_on_error=1:print_stacktrace=1`. ولم يُبلَّغ عن سلوك غير معرَّف. وتعمل حالة الاستنفاد في هذا البناء وتبلّغ `PASS`.

ويغطي `make CC=clang sanitize` أعلاه UndefinedBehaviorSanitizer من Clang، وقد نجح أيضاً.

## عبر المصرِّفات

```sh
make CC=clang test
```

النتيجة: نجحت ملفات الاختبار السبعة كلها مع Clang 23.1.5.

## فحص التثبيت

```sh
sh tests/install-check.sh
```

النتيجة: `installed static library and external consumer: PASS`. يثبّت السكربت في `DESTDIR` مرحلي، ويترجم مستهلكاً خارجياً مقابل الترويسة والأرشيف المثبَّتين، ويشغّله، ويزيل التثبيت، ويتحقق من إزالة الأرشيف والترويسة والترخيص.

## ما لا يُغطّى

- لم يُشغَّل ThreadSanitizer. هدف `make tsan` موجود لكنه اختياري.
- تتحقق اختبارات التلف من عمليات غير صالحة مختارة. وهي لا تعدّد كل تلف ممكن للبيانات الوصفية.
- النموذج عشوائي، لا شامل.
- لا تعمل حالة استنفاد فضاء العنوان تحت AddressSanitizer.

</div>
