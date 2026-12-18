// Allocate the remaining transparency across overlapping background layers.
// A tinted window base remains visible even while a new page is loading.
#[unsafe(no_mangle)]
pub extern "C" fn sly_layer_alpha(percent: u32, layers: u32) -> f64 {
    let target = percent.clamp(65, 100) as f64 / 100.;
    let base = target * 0.88;
    if layers == 0 {
        return base;
    }
    1. - ((1. - target) / (1. - base)).powf(1. / layers as f64)
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn nested() {
        for pct in 65..=100 {
            for n in 1..=8 {
                let actual = 1.
                    - (1. - sly_layer_alpha(pct, 0))
                        * (1. - sly_layer_alpha(pct, n)).powi(n as i32);
                assert!((actual - pct as f64 / 100.).abs() < 1e-8);
            }
        }
    }
    #[test]
    fn clamp() {
        assert_eq!(sly_layer_alpha(0, 0), sly_layer_alpha(65, 0));
        assert_eq!(sly_layer_alpha(101, 1), 1.);
    }
}
