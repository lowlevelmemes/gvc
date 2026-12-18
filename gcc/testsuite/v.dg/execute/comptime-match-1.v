// { dg-output-file "comptime-match-1.out" }
// Compile-time matches of values and of types.
const version = 123

$match @MOD {
	'main' {
		const in_mod = 'main'
	}
	$else {
		const in_mod = 'other'
	}
}

struct My {
	a int
	b f64
	c string
}

struct Bar {}

fn kind[T]() string {
	$match T {
		$int {
			return 'int'
		}
		$float {
			return 'float'
		}
		Bar {
			return 'Bar'
		}
		$else {
			return 'other'
		}
	}
}

fn pick[T]() bool {
	return $match T {
		i8 { true }
		i16 { true }
		$else { $compile_error('unsupported type') }
	}
}

fn main() {
	println(in_mod)
	os := 'windows'
	x := $match os {
		'linux' { 'linux' }
		'windows' { 'windows' }
		$else { 'unknown' }
	}
	println(x)
	v := version
	mut r := ''
	$match v {
		1, 2 {
			r += 'small'
		}
		123 {
			r += 'v123'
		}
		$else {
			r += 'unknown'
		}
	}
	println(r)
	a := 100
	b := 'x'
	r = ''
	$match $int {
		b {
			r += 'b'
		}
		a {
			r += 'a'
		}
	}
	println(r)
	r = ''
	$for f in My.fields {
		$match f.typ {
			int { r += '${f.name}=int,' }
			f64 { r += '${f.name}=f64,' }
			$else { r += '${f.name}=other,' }
		}
	}
	println(r)
	println(kind[int]())
	println(kind[f32]())
	println(kind[Bar]())
	println(kind[[]u8]())
	println(pick[i8]())
	println(pick[i16]())
}
