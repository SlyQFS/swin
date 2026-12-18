reports="${SWIN_REPORTS:-${XDG_STATE_HOME:-$HOME/.local/state}/swin/reports}"
if [[ -z ${SWIN_REPORTS:-} && -d ../../../System/Reports ]]; then
    reports=$(realpath ../../../System/Reports)
fi
mkdir -p "$reports"
