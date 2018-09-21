#!/usr/bin/perl
#
# Convert a binary file to an ABC-DOS ABS file
#

use bytes;

($file, $org, $entry) = @ARGV;

$org = oct $org if ( $org =~ /^0/ );

$entry = $org unless ( defined($entry) );

open(FILE, '<:raw', $file) or die "$0: $file: $!\n";

while ( ($l = read(FILE, $dd, 65536)) > 0 ) {
    $free = 0;
    $pad = 0;
    $csum = 0;
    $written = 0;
    for ( $i = 0 ; $i < $l ; $i++ ) {
	$c = ord(substr($dd,$i,1));

	if ( !$free ) {
	    if ( $written ) {
		# Write record terminator
		print pack("CCC", $csum, 0xff, 0x00);
		$csum = 0;
	    }
	    # Write ABS record header
	    $free = $l - $i;
	    # 7 bytes for header, 1 byte csum, 2 bytes temination (FF 00)
	    $free = 253-10 if ( $free > 253-10 );
	    $ah = ($org >> 8) & 0xff;
	    $al = $org & 0xff;
	    print pack("CCCCCCC", 0, $free, 0, $ah, ~$ah, $al, ~$al);
	    $written = 7;
	}

	print pack("C", $c);
	$csum = ($csum + $c) & 0xff;
	$org++;
	$free--;
	$written++;
    }

    # Terminate the final record
    if ( $written ) {
	print pack("C", $csum);
	$written++;

	# Not enough space for the entry point record, pad to next sector
	if ($written > 253-9) {
	    print pack("CC", $csum, 0xff, 0x00);
	    $written += 2;
	    while ($written < 253) {
		print pack("C", 0xe5);
		$written++;
	    }
	    $written = 0;
	}
    }

    # Write entry point record plus sector terminator
    $ah = ($entry >> 8) & 0xff;
    $al = $entry & 0xff;
    print pack("CCCCCCCCC", 0, 0, 0, $ah, ~$ah, $al, ~$al, 0xff, 0x00);
    $written += 9;
    while ($written < 253) {
	print pack("C", 0xe5);
	$written++;
    }

    close(FILE);
}

exit 0;
