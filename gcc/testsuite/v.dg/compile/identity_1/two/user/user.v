module user

import util

// get uses the module util beside this one.
pub fn get() string {
	return util.two_only()
}
