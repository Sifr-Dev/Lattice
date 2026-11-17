<div dir="rtl" align="right">

# البناء والتثبيت

[English](../BUILDING.md) | **العربية**

## المتطلبات

- مصرف C11. تستخدم البناءات المسجّلة GCC 16.2.1 وClang 23.1.5.
- GNU Make.
- خيوط POSIX و`fork` و`waitpid` لاختبارات التزامن والتلف.
- نظام POSIX. تستخدم الكومة `sbrk(2)`، فلا مسار أصلي على Windows.

## الأهداف

```sh
make                 # test executables and build/liblattice.a
make test            # build and run the full suite
make example         # build and run examples/demo.c
make bench           # build and run the Lattice and libc benchmarks
make asan            # AddressSanitizer build and test run
make ubsan           # UndefinedBehaviorSanitizer build and test run
make sanitize        # asan and ubsan
make tsan            # ThreadSanitizer, where the platform supports it
```

يترجم Makefile بـ `-std=c11` و`-Wall -Wextra -Wpedantic -Werror` وتحذيرات التحويل وتحذيرات التظليل والنماذج الصارمة وبقية الرايات في `WARNINGS`. وأي تحذير يُفشل البناء.

تقع ملفات أدوات التعقيم تحت `build/asan` و`build/ubsan` و`build/tsan`. بدّل المصرِّف بعد `make clean`؛ لا تُخلط كائنات GCC وClang.

يتجاوز تشغيل AddressSanitizer حالة استنفاد فضاء العنوان في `test_adversarial` لأن `RLIMIT_AS` يتعارض مع تعيين ظل أداة التعقيم. وتعمل الحالة في البناء العادي وبناء UndefinedBehaviorSanitizer.

## قياس الأداء

```sh
make bench
```

يبني هذا الأمر `build/bench_lattice` و`build/bench_libc` من `src/bench.c` نفسه ويشغّل كليهما. الحمل والخرج الخام وحدود القياس في [benchmarks.md](benchmarks.md).

## تفاصيل الاختبار

جرد الحالات ونتائج أدوات التعقيم وفحص التثبيت في [verification.md](verification.md). وتصميم المخصِّص في [architecture.md](architecture.md)، والحدود الإنتاجية في [limits.md](limits.md).

## التثبيت

```sh
make DESTDIR=/tmp/lattice-package PREFIX=/usr install
sh tests/install-check.sh
make uninstall
```

الترويسة المثبَّتة هي `lattice.h`، والأرشيف `liblattice.a`، ورموز التخصيص `lattice_*`. ويزيل `make uninstall` الأرشيف والترويسة والترخيص.

يجب أن يربط المستهلكون بـ `-pthread` لأن المكتبة تستخدم `pthread_mutex_t` داخلياً.

</div>
