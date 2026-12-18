// As with the official compiler, a file named for an architecture, as
// name.amd64.v, is compiled only for it, and its functions override those
// of the same name in name.v.  The module directory arch_files_1 has such
// files: with both, its functions would be defined twice.
module main

import arch_files_1

fn main() {
	k := arch_files_1.kind()
	$if amd64 {
		assert k == 'amd64'
	} $else $if arm64 {
		assert k == 'arm64'
	} $else $if i386 {
		assert k == 'i386'
	} $else $if rv64 {
		assert k == 'rv64'
	} $else {
		assert k == 'generic'
	}
	println(arch_files_1.both())
}

// { dg-do compile }
