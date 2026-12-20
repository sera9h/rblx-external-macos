// @limnixz
export function Button({ children, className = "", type = "button", ...props }) {
    return (
        <button
            type={type}
            data-solid
            className={`relative flex shrink-0 cursor-pointer items-center justify-center rounded-lg border border-stroke bg-white px-3.5 py-2 text-text-white shadow-[0_0.5px_1.5px_rgba(0,0,0,0.08)] hover:bg-[#f7f7f8] disabled:pointer-events-none disabled:opacity-50 ${className}`}
            {...props}
        >
            <span className="relative shrink-0 whitespace-nowrap text-center text-xs leading-[normal] [text-box-edge:cap_alphabetic] [text-box-trim:trim-both]">
                {children}
            </span>
        </button>
    );
}
