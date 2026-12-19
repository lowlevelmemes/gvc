// `$for param in f.params` iterates the parameters of the function F of
// the module, as it does those of a reflected method.
struct App {}

fn (a App) handler(id int, name string) {}

fn probe(first string, second []int, third ?f64) {}

fn main() {
	$for param in probe.params {
		println('${param.name}: ${typeof(param.typ).name}')
	}
	$for m in App.methods {
		$for param in m.params {
			println('${m.name} ${param.name}: ${typeof(param.typ).name}')
		}
	}
}

// { dg-output-file "reflect-fn-params-1.out" }
