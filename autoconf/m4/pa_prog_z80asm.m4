dnl --------------------------------------------------------------------------
dnl PA_PROG_Z80ASM([found], [not-found])
dnl
dnl Look for z80asm from z88dk, and try to make sure it supports
dnl the --reloc-info option and isn't some other z80 assembler.
dnl --------------------------------------------------------------------------
AC_DEFUN([PA_PROG_Z80ASM],
[_pa_check_z80asm='z88dk/z80asm z88dk-z80asm z80asm'
AC_ARG_WITH([z80asm],
    AS_HELP_STRING([--with-z80asm=name],
    [name of z88dk z80asm assembler with --reloc-info support]),
    [_pa_check_z80asm="'$withval' $_pa_check_z80asm"])

_pa_search_path_Z80ASM="${PATH_SEPARATOR}$PATH"
AC_ARG_WITH([z88dk],
    AS_HELP_STRING([--with-z88dk=path],
    [path to z88dk executables (used for z80asm)]),
    [_pa_search_path_Z80ASM="${PATH_SEPARATOR}${withval}${_pa_search_path_Z80ASM}"])

AC_CACHE_CHECK([for z80asm from zd88k],
[ac_cv_path_Z80ASM],
[AC_PATH_PROGS_FEATURE_CHECK([Z80ASM],
	[$_pa_check_z80asm],
	[AS_IF(["$ac_path_Z80ASM" 2>&1 | grep -q '^Z80 Module Assembler' > /dev/null 2>&1],
    [ac_cv_path_Z80ASM="$ac_path_Z80ASM"
     ac_path_Z80ASM_found=':'])
    ],
    [ac_cv_path_Z80ASM='not found'],
    [$_pa_search_path_Z80ASM])])

Z80ASM=z80asm
AS_IF([test x"$ac_cv_path_Z80ASM" != x'not found'],
[Z80ASM="$ac_cv_path_Z80ASM"
$1],
[$2])
AC_SUBST(Z80ASM)
])
