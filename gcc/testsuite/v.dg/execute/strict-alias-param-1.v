// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// The official compiler does not check the type parameters that an alias uses.

type KeyMaps = [4]map[T]string
type ValueMaps = [4]map[string]T

fn main() {
	k := KeyMaps{}
	v := ValueMaps{}
	println(k.len)
	println(v.len)
}

// { dg-output-file "strict-alias-param-1.out" }
