pub fn valid(hz: f64) -> bool {
    (24.0..=500.0).contains(&hz)
}
pub fn period(screen: f64, requested: f64) -> i64 {
    let hz = if valid(requested) {
        requested
    } else if valid(screen) {
        screen
    } else {
        60.0
    };
    (1e9 / hz).round() as i64
}
#[test]
fn rates() {
    assert_eq!(period(100., 0.), 10_000_000);
    assert_eq!(period(100., 144.), 6_944_444);
    assert_eq!(period(59.94, 0.), 16_683_350);
    assert_eq!(period(f64::NAN, -1.), 16_666_667);
}
