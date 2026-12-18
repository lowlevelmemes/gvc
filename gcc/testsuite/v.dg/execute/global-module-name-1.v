// As with the official compiler, a global named after its module is a
// value, whose fields `name.field` reads, rather than the module.
module global_module_name_1

struct Record {
	value int
}

__global global_module_name_1 = Record{
	value: 7
}

const value = 42

fn test_global_named_after_module() {
	assert global_module_name_1.value == 7
	assert value == 42
	println('ran')
}

// { dg-do run }
// { dg-options "-fv-test" }
// { dg-output "ran" }
