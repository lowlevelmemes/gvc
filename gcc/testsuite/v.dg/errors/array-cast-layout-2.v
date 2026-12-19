// As with the official compiler, arrays and maps do not cast between
// element types laid out differently; and, outside unsafe, unlike with the
// official compiler, an array of voidptrs does not cast to one of
// references, which would read them as references to a type.
fn main() {
	a := [u8(1), 2]
	_ = []i8(a) // { dg-error "cannot cast array" }
	_ = []u64(a) // { dg-error "cannot cast array" }
	f := [u8(1), 2]!
	_ = [2]u64(f) // { dg-error "cannot cast array" }
	m := map[string]u8{}
	_ = map[string]u64(m) // { dg-error "cannot cast map" }
	raw := []voidptr{}
	_ = []&int(raw) // { dg-error "reads its elements as references to another type" }
	_ = unsafe { []&int(raw) }
}
