// A lock block takes the shared fields that reflection loops give, which
// it locks as it does those that it names, and typeof(...).idx of what
// such a loop gives is that of the field's type.
struct Ab {
	a []int
}

struct Complex {
	a int
	b []Ab
	c string
	d map[string]int
}

struct MyS {
	a     int
	cache shared map[u64]string
}

fn encode[T](val T) []string {
	mut out := []string{}
	$for field in T.fields {
		same := typeof(val.$(field.name)).idx == field.typ
		name := typeof(val.$(field.name)).name
		out << '${field.name} ${same} ${name}'
	}
	return out
}

fn locked[T](val T) string {
	$for field in T.fields {
		$if field.is_shared {
			rlock val.$(field.name) {
				n := val.$(field.name).len
				return '${field.name} ${n}'
			}
		}
	}
	return ''
}

fn main() {
	println(encode(Complex{}))
	println(typeof[int]().idx == typeof(Complex{}.a).idx)
	println(locked(MyS{}))
}

// { dg-output-file "reflect-shared-lock-1.out" }
