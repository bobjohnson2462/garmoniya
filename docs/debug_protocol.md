# Протокол отладки (ИС-06)

Отладка выполнялась отладчиком GDB 15.2 (MinGW-w64) на тестовом исполняемом
файле `build\tests.exe`, собранном с `-O0 -g`. Протокол содержит пять
ситуаций; полные распечатки сессий сохранены в `docs/screens/debug_0*.txt`
(консольные «снимки экрана» отладчика).

## Ситуация 1. Условная точка останова: цена без цифр

**Задача.** Убедиться, что `parse_rub` отклоняет строку «руб.» и не
превращает её в 0 копеек.

```
(gdb) break parse_rub
(gdb) ignore 1 1              # пропустить первый вызов, остановиться на «руб.»
(gdb) run
Thread 1 hit Breakpoint 1, parse_rub (text="руб.", cents=@...: 1899050)
    at src\import_rules.cpp:160
(gdb) print text
$1 = "руб."
(gdb) bt 4
#0  parse_rub (text="руб.") at src/import_rules.cpp:160
#1  run_import_rules_tests (runner=...) at tests/test_import_rules.cpp:18
#2  main () at tests/test_main.cpp:26
(gdb) finish
Value returned is $2 = false
```

**Причина/результат.** После удаления нецифровых символов строка пуста,
функция возвращает `false`; вызывающий код отклоняет запись. Ранее дефект
был в том, что «руб.» оставляло точку, и строка ошибочно считалась числом —
исправлено фильтрацией символов (см. журнал дефектов, D-02).

## Ситуация 2. Наблюдение переменной: нормализация пола

**Задача.** Проверить, что значение «Ж» после нормализации становится «ж».

```
(gdb) break clean_gender
(gdb) run
Thread 1 hit Breakpoint 1, clean_gender (text="Ж") at import_rules_people.cpp:236
(gdb) print text
$1 = "Ж"
(gdb) next
(gdb) print t
$2 = "ж"
```

**Результат.** `norm_name` приводит кириллицу к нижнему регистру и заменяет
`ё`; ветка `compare(0, 2, "ж")` возвращает «ж». Значение сохраняется в БД
в допустимом домене `м/ж` (ограничение `ck_app_user_gender`).

## Ситуация 3. Стек вызовов: объединение дублей

**Задача.** Проследить путь от `find_duplicates` до операции DSU.

```
(gdb) break unite
(gdb) run
Thread 1 hit Breakpoint 1, unite (parent=..., rank=..., left=0, right=1)
    at src\duplicates.cpp:25
(gdb) bt 5
#0  unite (...) at duplicates.cpp:25
#1  merge_keys (...) at duplicates.cpp:49
#2  find_duplicates (clients=std::vector of length 2, ...) at duplicates.cpp:99
#3  run_duplicates_tests (...) at test_duplicates.cpp:36
#4  main () at test_main.cpp:24
(gdb) print left
$1 = 0
(gdb) print right
$2 = 1
```

**Результат.** Два клиента с одинаковым телефоном попадают в один список
`phones`, `merge_keys` вызывает `unite(0, 1)`. Стек подтверждает порядок
«индекс → объединение → DSU», заложенный в блок-схеме.

## Ситуация 4. Обработка исключения: проверка отсутствия throw

**Задача.** Убедиться, что ошибки обрабатываются кодами возврата, а не
исключениями (А.6), и что неверный email не приводит к исключению.

```
(gdb) catch throw
Catchpoint 1 (throw)
(gdb) break clean_email
(gdb) ignore 2 1
(gdb) run
Thread 1 hit Breakpoint 2, clean_email (text="bad@") at import_rules_people.cpp:279
(gdb) print text
$1 = "bad@"
(gdb) finish
Value returned is $2 = ""
(gdb) bt 4
#0  run_import_rules_tests (...) at test_import_rules.cpp:36
#1  main () at test_main.cpp:26
```

**Результат.** Catchpoint не сработал ни разу за весь прогон 89 проверок:
исключения не используются для управления потоком. Неверный email
обрабатывается возвратом пустой строки, вызывающий код помечает поле
как очищенное.

## Ситуация 5. Граничный случай: короткая дата

**Задача.** Проверить, что `iso_to_display` не читает за пределами строки
и возвращает прочерк для некорректной даты.

```
(gdb) break iso_to_display
(gdb) ignore 1 1
(gdb) run
Thread 1 hit Breakpoint 1, iso_to_display (iso_date="плохо") at dates.cpp:115
(gdb) print iso_date
$1 = "плохо"
(gdb) print iso_date.size()
$2 = 5
(gdb) finish
Value returned is $3 = "—"
```

**Результат.** Проверка `size() != 10` отсекает строку до обращения
к `iso_date[4]` и `iso_date[7]`. Это исправление дефекта D-01: раньше
короткая строка вызывала чтение за границей и аварийное завершение.

## Вывод

Все пять ситуаций подтвердили ожидаемое поведение после исправлений.
Отладчик применялся для условных точек останова, наблюдения переменных,
просмотра стека, контроля исключений и проверки граничных значений.
