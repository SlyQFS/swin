mod rate;
#[unsafe(no_mangle)]
pub extern "C" fn sly_period(screen: f64, requested: f64) -> i64 {
    rate::period(screen, requested)
}
