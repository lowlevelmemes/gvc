// { dg-do run }
// { dg-output-file "narrowed-print-whole-1.out" }

type Value = int | i64 | string

type AliasValue = Value

type NamedSum = int | string

fn (v NamedSum) str() string {
	return 'sum'
}

type NamedAlias = NamedSum

type GenericSum[T] = string | T

fn (v GenericSum[T]) str[T]() string {
	return 'generic sum'
}

type GenericSumAlias = GenericSum[int]

type GenericValue[T] = string | T

type GenericAlias[T] = GenericValue[T]

fn (v GenericAlias[T]) str[T]() string {
	return 'generic alias'
}

type Tagged = Value

fn (t Tagged) str() string {
	return 'tagged'
}

struct TaggedHolder {
	a Tagged
}

type Alias1 = Value

type Alias2 = Alias1

fn shared_text(shared a Alias2) string {
	rlock a {
		if a is int {
			return '${a}'
		}
	}
	return 'not int'
}

fn main() {
	// Without a str() of its own, a narrowed value prints as such.
	a := AliasValue(Value(int(5)))
	if a is int {
		println(a)
		println('[${a:3}]')
	}
	// With one, as the sum or an alias of it declares, it prints whole.
	b := NamedAlias(NamedSum(5))
	if b is int {
		println(b)
		println('${b}')
	}
	c := GenericSumAlias(GenericSum[int](6))
	if c is int {
		println(c)
	}
	d := GenericAlias[int](GenericValue[int](7))
	if d is int {
		println('${d}')
	}
	e := Tagged(Value(int(5)))
	if e is int {
		println(e)
	}
	h := TaggedHolder{Tagged(Value(int(5)))}
	if h.a is int {
		println(h.a)
		println('${h.a}')
	}
	arr := [Tagged(Value(int(5)))]
	if arr[0] is int {
		println(arr[0])
	}
	// So does one of a shared variable.
	shared s := Alias2(Alias1(Value(42)))
	rlock s {
		if s is int {
			println('${s}')
			println('[${s:24}]')
		}
	}
	println(shared_text(shared s))
	// A sum itself with one prints what it holds.
	n := NamedSum(8)
	if n is int {
		println(n)
		println('${n}')
	}
}
