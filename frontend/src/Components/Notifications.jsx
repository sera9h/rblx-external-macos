// @limnixz
import { IconX } from "@tabler/icons-react";
import { dismissNotification, notify, useNotifications } from "../utils/notifications";
import { Button } from "./Button";

function Notification({ id, title, message, duration, error, leaving }) {
    const copyError = async () => {
        try {
            await navigator.clipboard.writeText(String(error));
        } catch (copyFailure) {
            notify({
                title: "could not copy error",
                message: copyFailure instanceof Error ? copyFailure.message : String(copyFailure),
                error: copyFailure,
            });
        } finally {
            dismissNotification(id);
        }
    };

    return (
        <div
            className="notification-wrap-in grid transition-[grid-template-rows] duration-300 ease-slow"
            style={{ gridTemplateRows: leaving ? "0fr" : "1fr" }}
        >
            <div className={`min-h-0 ${leaving ? "overflow-hidden" : ""}`}>
                <div className="pb-2">
                    <div
                        data-solid
                        className={`notification relative w-full overflow-hidden rounded-2xl border-2 border-stroke bg-toolbar shadow-[0_8px_24px_rgba(0,0,0,0.45)] ${
                            leaving ? "notification-out pointer-events-none" : "notification-in pointer-events-auto"
                        }`}
                    >
                        <div className="flex items-start gap-3 px-3.5 pt-3 pb-2">
                            <div className="min-w-0 flex-1 pt-0.5">
                                <p className="truncate text-sm font-medium leading-5 text-text-white">{title}</p>
                                {message && (
                                    <p className="mt-0.5 text-xs leading-snug text-text-white/60">{message}</p>
                                )}
                            </div>
                            <button
                                type="button"
                                aria-label="Dismiss"
                                onClick={() => dismissNotification(id)}
                                className="rounded-md p-0.5 cursor-pointer text-text-white/60 transition-colors border-2 border-transparent hover:border-hover"
                            >
                                <IconX className="size-4.5" />
                            </button>
                        </div>
                        {error != null && (
                            <div className="flex justify-end px-3.5 pb-3">
                                <Button onClick={copyError}>copy error</Button>
                            </div>
                        )}
                        {duration > 0 && (
                            <div className="absolute inset-x-0 bottom-0 h-[3px] bg-divider">
                                <div
                                    key={id}
                                    className="notification-progress h-full bg-tb-button"
                                    style={{ animationDuration: `${duration}ms` }}
                                    onAnimationEnd={() => dismissNotification(id)}
                                />
                            </div>
                        )}
                    </div>
                </div>
            </div>
        </div>
    );
}

export function Notifications() {
    const notifications = useNotifications();

    return (
        <div className="pointer-events-none fixed right-4 top-4 z-40 flex w-[min(20rem,calc(100vw-2rem))] flex-col">
            {notifications.map((item) => (
                <Notification key={item.id} {...item} />
            ))}
        </div>
    );
}
