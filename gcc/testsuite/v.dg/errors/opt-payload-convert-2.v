// Options and results convert only where their payloads do, as with the
// official compiler: not to an unrelated type, nor to a reference to the
// payload.
struct Item {
	n int
}

fn num() ?int {
	return 1
}

fn item() !Item {
	return Item{}
}

fn text() ?string {
	return num() // { dg-error "cannot use" }
}

fn ref() !&Item {
	return item() // { dg-error "cannot use" }
}

fn main() {
	_ = text()
	_ = ref()!
}
