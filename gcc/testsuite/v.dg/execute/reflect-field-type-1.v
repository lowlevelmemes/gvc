// typeof, sizeof and isreftype of the variable of a loop over the fields
// of a struct are those of the field's type.
struct App {
	a string
	f u64
	g []int
	h &int
	i u8
}

fn main() {
	$for field in App.fields {
		println('${field.name} ${typeof(field).name} ${sizeof(field)} ${isreftype(field)}')
	}
}

// { dg-output-file "reflect-field-type-1.out" }
