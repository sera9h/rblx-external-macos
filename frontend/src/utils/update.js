// checks github for a newer build of seraph. sends no data, just a public GET.
const REPO = "sera9h/rblx-external-macos";
const BRANCH = "main";

// the commit this build was made from, injected by vite at build time ("" for a zip / dev build)
export const buildCommit = typeof __SERAPH_COMMIT__ === "string" ? __SERAPH_COMMIT__ : "";

export const repoUrl = `https://github.com/${REPO}`;

// returns { behind, latest } — behind is true when github has a newer commit.
// throws when offline or the build has no commit to compare against.
export async function checkForUpdate() {
    if (!buildCommit) throw new Error("this build has no version to compare");

    const response = await fetch(`https://api.github.com/repos/${REPO}/commits/${BRANCH}`, {
        headers: { Accept: "application/vnd.github+json" },
        cache: "no-store",
    });
    if (!response.ok) throw new Error(`github returned ${response.status}`);

    const data = await response.json();
    const latest = typeof data.sha === "string" ? data.sha.slice(0, buildCommit.length) : "";
    if (!latest) throw new Error("no commit in github's answer");

    return { behind: latest !== buildCommit, latest };
}

// recent commits on the main branch, newest first, for the in-app changelog.
export async function recentCommits(count = 8) {
    const response = await fetch(`https://api.github.com/repos/${REPO}/commits?sha=${BRANCH}&per_page=${count}`, {
        headers: { Accept: "application/vnd.github+json" },
        cache: "no-store",
    });
    if (!response.ok) throw new Error(`github returned ${response.status}`);

    const data = await response.json();
    if (!Array.isArray(data)) throw new Error("unexpected answer from github");

    return data.map((entry) => ({
        sha: typeof entry.sha === "string" ? entry.sha.slice(0, 7) : "",
        // first line of the commit message only
        message: (entry?.commit?.message ?? "").split("\n")[0],
        date: entry?.commit?.author?.date ?? "",
    }));
}
