// As with the official compiler, a module finds the modules it imports
// beside it, in the library, and then in the directories above it: the
// module lookup_1.reader imports owner, which is lookup_1/owner.  A
// directory without V files for the build, such as lookup_1/reader/strings
// with only a test, is no module: reader's strings is the library's.
module main

import lookup_1.reader

fn main() {
	println(reader.read())
}

// { dg-do compile }
