// { dg-do compile }
// A type parameter that an alias does not declare is an unknown type.

type KeyMaps = [4]map[T]string // { dg-error "unknown type .T." }

fn main() {
	k := KeyMaps{}
	println(k.len)
}
