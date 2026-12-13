// @limnixz
import { getInstances } from "./backend";

const maxInFlight = 4;
const reservedForUser = 1;
const ttl = 30000;

const pages = new Map();
const jobs = new Map();
const queues = { high: [], low: [] };
let active = 0;
let generation = 0;

const keyOf = (endpoint) => endpoint.replace(/^\/+/, "");

function pump() {
    while (active < maxInFlight) {
        const lowAllowed = active < maxInFlight - reservedForUser;
        const job = queues.high.shift() ?? (lowAllowed ? queues.low.shift() : undefined);
        if (!job) return;
        active += 1;
        getInstances(job.key)
            .then(
                (page) => {
                    if (job.generation === generation) pages.set(job.key, { page, at: Date.now() });
                    job.resolve(page);
                },
                (error) => job.reject(error),
            )
            .finally(() => {
                active -= 1;
                if (jobs.get(job.key) === job) jobs.delete(job.key);
                pump();
            });
    }
}

export function loadInstances(endpoint = "instances", priority = "low") {
    const key = keyOf(endpoint);
    const hit = pages.get(key);
    if (hit && Date.now() - hit.at < ttl) return Promise.resolve(hit.page);

    const existing = jobs.get(key);
    if (existing) {
        if (priority === "high") {
            const index = queues.low.indexOf(existing);
            if (index >= 0) {
                queues.low.splice(index, 1);
                queues.high.push(existing);
                pump();
            }
        }
        return existing.promise;
    }

    const job = { key, generation };
    job.promise = new Promise((resolve, reject) => {
        job.resolve = resolve;
        job.reject = reject;
    });
    jobs.set(key, job);
    queues[priority === "high" ? "high" : "low"].push(job);
    pump();
    return job.promise;
}

export function invalidateInstances() {
    generation += 1;
    pages.clear();
    jobs.clear();
    for (const queue of [queues.high, queues.low]) {
        for (const job of queue.splice(0)) {
            job.reject(Object.assign(new Error("cancelled"), { cancelled: true }));
        }
    }
}
