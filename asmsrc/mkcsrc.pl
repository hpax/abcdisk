#!/usr/bin/perl

# Convert a binary and a map file to a C file

use bytes;
use strict;

my ($prefix, $bin, $map, $c, $h) = @ARGV;

open(BIN, '<:raw', $bin) or die;
open(MAP, '<', $map) or die;
open(C, '>', $c) or die;
open(H, '>', $h) or die;

my $bindata;
my $binlen = read(BIN, $bindata, 65536);

close(BIN);

my %syms = ();
while (defined(my $line = <MAP>)) {
    if ($line =~ /^(\S+)\s*\=\s*\$([0-9a-f]{4})\s*\;/i) {
	$syms{$1} = hex $2;
    }
}
close(MAP);

# Symbols sorted in order of appearance
my @ssym = sort { $syms{$a} <=> $syms{$b} } keys(%syms);

my $hguard = "BIN_\U$h";
$hguard =~ s/[^A-Z0-9_]/_/g;

print H "#ifndef $hguard\n";
print H "#define $hguard 1\n\n";

print H "extern unsigned char ${prefix}_bin[${binlen}];\n\n";

foreach my $s (@ssym) {
    printf H "#define %-31s 0x%04x\n", $prefix.'_SYM_'.$s, $syms{$s};
}

print H "\n#endif /* $hguard */\n";

close(H);

print C "#include \"$h\"\n\n";

print C "unsigned char ${prefix}_bin[${binlen}] = {\n";

my $rlen = 0;
my $pfx = "\t";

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

close(C);
