// { dg-do compile }
// The functions of anonymous types are merged with those of other modules by
// their names, which say where the types are declared, or what their fields are.

struct Holder {
	inner struct {
		a int
	}
}

fn main() {
	h := Holder{}
	println(h.inner)
	println(struct { b: 2 })
}

// { dg-final { scan-assembler "_VAnonStruct_anon_name_1_v_6_8" } }
// { dg-final { scan-assembler "_VAnonLit_" } }
