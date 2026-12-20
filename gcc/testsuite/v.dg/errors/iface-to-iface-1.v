// { dg-do compile }
// An interface is another one where it declares all that the other does, alike,
// and a cast makes it only one that it embeds, as with the official compiler.

interface Any {}

interface Reader {
	name string
	read(n int) int
}

interface ReadWriter {
	Reader
	write(n int)
}

interface Alike {
	name string
	read(n int) int
	close()
}

interface ReadsText {
	read(n int) string
}

interface ReadsMore {
	read(n int, m int) int
}

interface ReadsAny {
	read(n string) int
}

interface Unsafe {
	@[unsafe]
	read(n int) int
}

interface Changes {
mut:
	read(n int) int
}

interface Renames {
mut:
	name string
}

struct Dev {
mut:
	name string
}

fn (d Dev) read(n int) int {
	return n
}

fn (d Dev) write(n int) {}

fn (d Dev) close() {}

fn reader(r Reader) {
	println(r.read(1))
}

fn text(r ReadsText) {}

fn more(r ReadsMore) {}

fn any_arg(r ReadsAny) {}

fn changes(c Changes) {}

fn renames(r Renames) {}

fn main() {
	rw := ReadWriter(Dev{})
	reader(rw)
	reader(Reader(rw))
	al := Alike(Dev{})
	reader(al)
	_ := Reader(al) // { dg-error "cannot implement interface 'Reader' with a different interface 'Alike'; use 'as Reader'" }
	_ := al as Reader
	r := Reader(Dev{})
	text(r) // { dg-error "'Reader' does not implement interface 'ReadsText': method `read` has a different return type" }
	more(r) // { dg-error "'Reader' does not implement interface 'ReadsMore': method `read` has a different number of parameters" }
	any_arg(r) // { dg-error "'Reader' does not implement interface 'ReadsAny': method `read` has different parameter types" }
	changes(r) // { dg-error "'Reader' does not implement interface 'Changes': method `read` is not in a `mut:` section" }
	renames(r) // { dg-error "'Reader' does not implement interface 'Renames': field `name` is not in a `mut:` section" }
	reader(Any(Dev{})) // { dg-error "'Any' does not implement interface 'Reader': missing method `read`" }
	u := Unsafe(Dev{})
	mut l := []Reader{}
	l << rw
	l << u // { dg-error "does not implement interface 'Reader'" }
	println(l.len)
}
