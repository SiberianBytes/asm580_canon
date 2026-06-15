@echo off
REM Regression tests for asm580 REF (Dima/asm580_canon.cpp)
REM Usage: run from Dima\ after building asm580.exe

setlocal
set ASM=asm580.exe
if not exist %ASM% set ASM=asm580

if not exist %ASM% (
  echo Error: build asm580 first: g++ -std=c++11 -o asm580.exe asm580_canon.cpp
  exit /b 1
)

set FAIL=0
echo === REF regression tests ===

for %%f in (test_equ test_macro test_if test_rept test_section test_phase8 test_cpu test_8085 test_struct test_irp test_exitm test_pragma_once test_atf test_proc test_pseudo test_ldir test_lddr test_ldi test_cpi test_cpir test_cpd test_cpdr test_ini test_inir test_outi test_otir test_ind test_indr test_outd test_outdr) do (
  echo [%%f]
  %ASM% %%f.asm %%f.out.bin
  if errorlevel 1 set FAIL=1
)

echo === Golden byte verify ===
for %%f in (test_8085 test_struct test_irp test_exitm test_pragma_once test_atf test_proc test_pseudo test_ldir test_lddr test_ldi test_cpi test_cpir test_cpd test_cpdr test_ini test_inir test_outi test_otir test_ind test_indr test_outd test_outdr) do (
  if exist %%f.golden.bin (
    fc /b %%f.out.bin %%f.golden.bin >nul 2>&1
    if errorlevel 1 (
      echo FAIL golden: %%f
      set FAIL=1
    )
  )
)

echo [test_warn -W]
%ASM% test_warn.asm test_warn.out.bin -W
if errorlevel 1 set FAIL=1

echo [test_public -f obj]
%ASM% test_public.asm test_public.out.obj -f obj
if errorlevel 1 set FAIL=1

echo [test_link two modules]
%ASM% test_link_mod1.asm test_link_mod1.obj -f obj
if errorlevel 1 set FAIL=1
%ASM% test_link_mod2.asm test_link_mod2.obj -f obj
if errorlevel 1 set FAIL=1
if exist link580.exe (
  link580.exe test_link.out.bin test_link_mod1.obj test_link_mod2.obj --hex test_link.out.hex --map test_link.out.map --sym test_link.out.sym
  if errorlevel 1 set FAIL=1
) else if exist ..\build\Dima_link580.exe (
  ..\build\Dima_link580.exe test_link.out.bin test_link_mod1.obj test_link_mod2.obj --hex test_link.out.hex --map test_link.out.map --sym test_link.out.sym
  if errorlevel 1 set FAIL=1
)

echo [test_link_org ORG 0x100 via obj v2]
%ASM% test_link_org.asm test_link_org.obj -f obj
if errorlevel 1 set FAIL=1
if exist link580.exe (
  link580.exe test_link_org.link.bin test_link_org.obj
  if errorlevel 1 set FAIL=1
) else if exist ..\build\Dima_link580.exe (
  ..\build\Dima_link580.exe test_link_org.link.bin test_link_org.obj
  if errorlevel 1 set FAIL=1
)
if exist test_link_org.out.bin (
  fc /b test_link_org.out.bin test_link_org.link.bin >nul 2>&1
  if errorlevel 1 set FAIL=1
)

if %FAIL%==0 (
  echo.
  echo ALL OK
  exit /b 0
) else (
  echo.
  echo FAILED
  exit /b 1
)
