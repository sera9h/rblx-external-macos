// @limnixz
export function Button({ children, className = "", type = "button", ...props }) {
    return (
        <button
            type={type}
            data-solid
            className={`relative flex shrink-0 cursor-pointer items-center justify-center rounded-lg bg-white/[0.07] px-3.5 py-2 text-text-white hover:bg-white/[0.12] disabled:pointer-events-none disabled:opacity-50 ${className}`}
            {...props}
        >
            <span className="relative shrink-0 whitespace-nowrap text-center text-xs leading-[normal] [text-box-edge:cap_alphabetic] [text-box-trim:trim-both]">
                {children}
            </span>
        </button>
    );
}
