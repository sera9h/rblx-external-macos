// @limnixz
export function Button({ children, className = "", type = "button", ...props }) {
    return (
        <button
            type={type}
            data-solid
            className={`relative flex shrink-0 cursor-pointer items-center justify-center rounded-[0.5625rem] border border-button-stroke bg-button px-3 py-2 text-text-black disabled:pointer-events-none disabled:opacity-50 ${className}`}
            {...props}
        >
            <span className="relative shrink-0 whitespace-nowrap text-center text-[0.625rem] leading-[normal] [text-box-edge:cap_alphabetic] [text-box-trim:trim-both]">
                {children}
            </span>
        </button>
    );
}
