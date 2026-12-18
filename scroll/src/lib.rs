// Retarget from the current position when the user reverses direction.
#[unsafe(no_mangle)]
pub extern "C" fn sly_target(current: f64, pending: f64, step: f64, low: f64, high: f64) -> f64 {
    if ![current, pending, step, low, high]
        .iter()
        .all(|v| v.is_finite())
        || high < low
    {
        return current;
    }
    let anchor = if step * (pending - current) < 0. {
        current
    } else {
        pending
    };
    (anchor + step).clamp(low, high)
}
#[unsafe(no_mangle)]
pub extern "C" fn sly_position(from: f64, to: f64, ms: f64, period: f64, duration: f64) -> f64 {
    let t = ((ms + period.min(10.)) / duration).clamp(0., 1.);
    // Cubic Hermite with a small initial speed and a zero-speed endpoint.
    let f = t * (0.45 + t * (2.1 - 1.55 * t));
    from + (to - from) * f.clamp(0., 1.)
}
#[test]
fn bounds() {
    assert_eq!(sly_target(15., 25., -5., 0., 100.), 10.);
    assert_eq!(sly_target(15., 25., 5., 0., 100.), 30.);
    assert_eq!(sly_target(15., 25., 90., 0., 100.), 100.);
    assert_eq!(sly_target(15., 25., -90., 0., 100.), 0.);
    assert_eq!(sly_target(15., 25., -90., 0., -5.), 15.);
}
#[test]
fn trajectory() {
    for hz in [60., 100., 120., 144., 165., 240.] {
        let mut last = 0.;
        for i in 0..=125 {
            let y = sly_position(0., 60., i as f64, 1000. / hz, 124.);
            assert!(y >= last && y <= 60.);
            last = y;
        }
        assert_eq!(last, 60.);
    }
}

#[test]
fn burst() {
    let pos = |ms: f64| sly_position(0., 60., ms, 10., 135.);
    assert!(pos(0.) > 0. && pos(0.) < 3.);
    assert_eq!(pos(140.) + pos(200.), 120.);
    for i in 0..135 {
        assert!(pos(i as f64 + 10.) - pos(i as f64) < 7.);
    }
}
