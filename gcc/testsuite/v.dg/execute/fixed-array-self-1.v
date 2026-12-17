// A fixed array of a struct that a function type of one of the struct's
// fields takes is laid out with the struct.
struct Vertex {
	value f32
	sum   fn ([2]Vertex) f32 = unsafe { nil }
}

fn main() {
	v := Vertex{
		sum: fn (values [2]Vertex) f32 {
			return values[0].value + values[1].value
		}
	}
	println(v.sum([Vertex{ value: 11 }, Vertex{ value: 13 }]!))
}

// { dg-do run }
// { dg-output-file "fixed-array-self-1.out" }
