// @limnixz
export function Divider({ className = "w-[75%]" }) {
    return <div className={`shrink-0 self-center rounded-full bg-divider ${className}`} style={{ height: "var(--divider-height)" }} />;
}
