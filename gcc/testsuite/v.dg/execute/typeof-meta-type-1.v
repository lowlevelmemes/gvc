// typeof() of a property of a type that is a type, `T.key_type` say, is
// that type, as with the official compiler.
module main

fn t[T](a T) string {
	$if a is $map {
		mut s := ''
		s += '${typeof[T]().name}\n'
		s += '${T.key_type == typeof[u8]().idx} | ${typeof(T.key_type).name} | ${typeof[T]().key_type == typeof[u8]().idx} | ${typeof(typeof[T]().key_type).name}\n'
		s += '${T.value_type == typeof[string]().idx} | ${typeof(T.value_type).name} | ${typeof[T]().value_type == typeof[string]().idx} | ${typeof(typeof[T]().value_type).name}\n'
		s += '${T.idx == typeof[T]().idx} | ${typeof(T.idx).name} | ${typeof(typeof[T]().idx).name}'
		return s
	} $else $if a is $array {
		return '${typeof[T]().name} >> ${T.element_type == typeof[rune]().idx} | ${typeof(T.element_type).name} | ${typeof[T]().element_type == typeof[rune]().idx} | ${typeof(typeof[T]().element_type).name}'
	}
	return ''
}

fn main() {
	println(t(map[u8]string{}))
	println(t([]rune{}))
}

// { dg-do run }
// { dg-output-file "typeof-meta-type-1.out" }
