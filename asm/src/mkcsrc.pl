#!/usr/bin/perl

# Convert a flat binary and its ELF text symbols to C.
# Copyright (C) 2026 H. Peter Anvin <hpa@zytor.com>

use bytes;
use strict;
use File::Basename qw(basename);
use File::Spec;

my ($prefix, $bin, $sym, $c, $h, $i) = @ARGV;

if (!defined($h)) {
    die "Usage: $0 prefix file.bin file.sym file.c file.h [common.h]\n";
}

open(BIN, '<:raw', $bin) or die "$bin: $!\n";
open(SYM, '<', $sym) or die "$sym: $!\n";

my $bindata;
my $binlen = read(BIN, $bindata, 65537);
defined($binlen) or die "$bin: $!\n";
$binlen > 0 && $binlen <= 65536 or die "$bin: invalid Z80 binary size\n";

close(BIN);

my %syms = ();
while (defined(my $line = <SYM>)) {
    # POSIX nm output: name type value [size]. Only exported text symbols
    # are byte offsets into the loader linked at address zero.
    if ($line =~ /^([A-Za-z_][A-Za-z0-9_]*)\s+T\s+([0-9A-Fa-f]+)(?:\s|$)/) {
	my ($name, $offset) = ($1, hex $2);
	$offset <= $binlen or die "$sym: $name is outside $bin\n";
	$syms{$name} = $offset;
    }
}
close(SYM);

# Symbols sorted in order of appearance
my @ssym = sort { $syms{$a} <=> $syms{$b} || $a cmp $b } keys(%syms);

my $hbase = basename($h);
my $hguard = "BIN_\U$hbase";
$hguard =~ s/[^A-Z0-9_]/_/g;

open(C, '>', $c) or die "$c: $!\n";
open(H, '>', $h) or die "$h: $!\n";

print H "#ifndef $hguard\n";
print H "#define $hguard 1\n\n";

print H "extern unsigned char ${prefix}_bin[${binlen}];\n\n";

foreach my $s (@ssym) {
    printf H "#define %-31s 0x%04x\n", $prefix.'_SYM_'.$s, $syms{$s};
}

print H "\n#endif /* $hguard */\n";

close(H) or die "$h: $!\n";

print C "#include \"$hbase\"\n\n";

print C "unsigned char ${prefix}_bin[${binlen}] = {\n";

my @bin = unpack("C*", $bindata);

my $pfx = "\t";
my $rlen = 0;
for (my $i = 0; $i < $binlen; $i++) {
    printf C '%s0x%02x', $pfx, shift(@bin);
    $rlen++;
    if ($rlen >= 8) {
	$pfx = ",\n\t";
	$rlen = 0;
    } else {
	$pfx = ", ";
    }
}
printf C "\n};\n";

close(C) or die "$c: $!\n";

if ($i) {
    # See if we need to append this to the common include file
    my ($ivol,$idir,$ifile) = File::Spec->splitpath($i);
    my $habs = File::Spec->rel2abs($h);
    my $found = 0;
    $idir = File::Spec->catdir($ivol, $idir) if ($ivol ne '');

    open(I, '+>>', $i) or die;
    while (defined(my $line = <I>)) {
	chomp $line;
	if ($line =~ /^\s*\#\s*include\s+\"(.*)\"\s*$/) {
	    my $iabs = File::Spec->rel2abs($1, $idir);
	    $found = 1 if ($habs eq $iabs);
	}
    }

    if (!$found) {
	# Need to add this header to the common include file
	printf I "#include \"%s\"\n", File::Spec->abs2rel($habs, $idir);
    }
    close(I);
}

exit(0);
