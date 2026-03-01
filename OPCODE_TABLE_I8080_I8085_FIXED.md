## Эталонная таблица опкодов Intel 8080 / i8085

**Источник:** вручную составленная версия
**Исправления:** устранены ошибки в недокументированных/зарезервированных опкодах; добавлены инструкции расширения **i8085**.

**Обозначения:**
- *(undoc 8080)* — на i8080 опкод выполняется как NOP (недокументировано), мнемоника для совместимости.
- *(8085)* — инструкция, существующая только в i8085 (отсутствует в оригинальном i8080).
- Строки без пометки — стандартные инструкции, общие для i8080 и i8085.

---

### Таблица: index = opcode (0x00–0xFF)

```text
OpCodeTable: array[0..255] of string = (
  // $00-$07
  'NOP',    'LXI B,', 'STAX B', 'INX B',  'INR B',  'DCR B',  'MVI B,', 'RLC',
  // $08-$0F  [$08 = DSUB на i8085; на i8080 — undoc NOP]
  'DSUB',   'DAD B',  'LDAX B', 'DCX B',  'INR C',  'DCR C',  'MVI C,', 'RRC',
  // $10-$17  [$10 = ARHL на i8085]
  'ARHL',   'LXI D,', 'STAX D', 'INX D',  'INR D',  'DCR D',  'MVI D,', 'RAL',
  // $18-$1F  [$18 = RDEL на i8085]
  'RDEL',   'DAD D',  'LDAX D', 'DCX D',  'INR E',  'DCR E',  'MVI E,', 'RAR',
  // $20-$27  [$20 = RIM на i8085]
  'RIM',    'LXI H,', 'SHLD',   'INX H',  'INR H',  'DCR H',  'MVI H,', 'DAA',
  // $28-$2F  [$28 = LDHI на i8085]
  'LDHI',   'DAD H',  'LHLD',   'DCX H',  'INR L',  'DCR L',  'MVI L,', 'CMA',
  // $30-$37  [$30 = SIM на i8085]
  'SIM',    'LXI SP,','STA',    'INX SP', 'INR M',  'DCR M',  'MVI M,', 'STC',
  // $38-$3F  [$38 = LDSI на i8085]
  'LDSI',   'DAD SP', 'LDA',    'DCX SP', 'INR A',  'DCR A',  'MVI A,', 'CMC',

  // $40-$7F  MOV r,r; $76 = HLT
  'MOV B,B','MOV B,C','MOV B,D','MOV B,E','MOV B,H','MOV B,L','MOV B,M','MOV B,A',
  'MOV C,B','MOV C,C','MOV C,D','MOV C,E','MOV C,H','MOV C,L','MOV C,M','MOV C,A',
  'MOV D,B','MOV D,C','MOV D,D','MOV D,E','MOV D,H','MOV D,L','MOV D,M','MOV D,A',
  'MOV E,B','MOV E,C','MOV E,D','MOV E,E','MOV E,H','MOV E,L','MOV E,M','MOV E,A',
  'MOV H,B','MOV H,C','MOV H,D','MOV H,E','MOV H,H','MOV H,L','MOV H,M','MOV H,A',
  'MOV L,B','MOV L,C','MOV L,D','MOV L,E','MOV L,H','MOV L,L','MOV L,M','MOV L,A',
  'MOV M,B','MOV M,C','MOV M,D','MOV M,E','MOV M,H','MOV M,L','HLT',    'MOV M,A',
  'MOV A,B','MOV A,C','MOV A,D','MOV A,E','MOV A,H','MOV A,L','MOV A,M','MOV A,A',

  // $80-$BF  ADD/ADC/SUB/SBB/ANA/XRA/ORA/CMP
  'ADD B',  'ADD C',  'ADD D',  'ADD E',  'ADD H',  'ADD L',  'ADD M',  'ADD A',
  'ADC B',  'ADC C',  'ADC D',  'ADC E',  'ADC H',  'ADC L',  'ADC M',  'ADC A',
  'SUB B',  'SUB C',  'SUB D',  'SUB E',  'SUB H',  'SUB L',  'SUB M',  'SUB A',
  'SBB B',  'SBB C',  'SBB D',  'SBB E',  'SBB H',  'SBB L',  'SBB M',  'SBB A',
  'ANA B',  'ANA C',  'ANA D',  'ANA E',  'ANA H',  'ANA L',  'ANA M',  'ANA A',
  'XRA B',  'XRA C',  'XRA D',  'XRA E',  'XRA H',  'XRA L',  'XRA M',  'XRA A',
  'ORA B',  'ORA C',  'ORA D',  'ORA E',  'ORA H',  'ORA L',  'ORA M',  'ORA A',
  'CMP B',  'CMP C',  'CMP D',  'CMP E',  'CMP H',  'CMP L',  'CMP M',  'CMP A',

  // $C0-$CF
  'RNZ',    'POP B',  'JNZ',    'JMP',    'CNZ',    'PUSH B', 'ADI',    'RST 0',
  'RZ',     'RET',    'JZ',     'RSTV',   'CZ',     'CALL',   'ACI',    'RST 1',
  //                             ^^^^ $CB = RSTV (i8085); на i8080 — undoc NOP

  // $D0-$DF
  'RNC',    'POP D',  'JNC',    'OUT',    'CNC',    'PUSH D', 'SUI',    'RST 2',
  'RC',     'SHLX',   'JC',     'IN',     'CC',     'JNX5',   'SBI',    'RST 3',
  //         ^^^^ $D9 = SHLX (i8085)              ^^^^ $DD = JNX5 (i8085)

  // $E0-$EF
  'RPO',    'POP H',  'JPO',    'XTHL',   'CPO',    'PUSH H', 'ANI',    'RST 4',
  'RPE',    'PCHL',   'JPE',    'XCHG',   'CPE',    'LHLX',   'XRI',    'RST 5',
  //                                                 ^^^^ $ED = LHLX (i8085)

  // $F0-$FF
  'RP',     'POP PSW','JP',     'DI',     'CP',     'PUSH PSW','ORI',   'RST 6',
  'RM',     'SPHL',   'JM',     'EI',     'CM',     'JX5',    'CPI',    'RST 7'
  //                                                 ^^^^ $FD = JX5 (i8085)
);
```

---

## Примечания по i8085-инструкциям

### Операнды (количество байт инструкции)

| Мнемоника | Байт | Описание |
|-----------|------|----------|
| `DSUB`    | 1    | HL = HL − BC |
| `ARHL`    | 1    | Arithmetic shift HL right; старший бит = CY |
| `RDEL`    | 1    | Rotate DE left through Carry |
| `RIM`     | 1    | Читает маску прерываний в A |
| `SIM`     | 1    | Устанавливает маску прерываний из A |
| `LDHI`    | 2    | HL = SP + imm8 |
| `LDSI`    | 2    | SP = SP + imm8 (де-факто: DE = SP + imm8) |
| `RSTV`    | 1    | RST 40h если V (overflow) |
| `SHLX`    | 1    | (DE) ← HL |
| `LHLX`    | 1    | HL ← (DE) |
| `JNX5`    | 3    | Jump if not X5 (underdocumented flag) |
| `JX5`     | 3    | Jump if X5 |

> **Внимание:** `LDHI` и `LDSI` — двухбайтовые (имеют immediate-операнд), все остальные i8085-расширения однобайтовые. Это важно учитывать в дизассемблере при определении длины инструкции.

### Совместимость с i8080

Программы, написанные для i8080, полностью совместимы с i8085 — расширенные опкоды были зарезервированы как `NOP`-эквиваленты на оригинальном i8080 и не использовались. На i8085 они получили новые функции, не нарушая совместимости.
