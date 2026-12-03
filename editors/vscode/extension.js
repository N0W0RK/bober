// Starts bober lsp in the workspace's root, where its paths are relative to: the bober the bober.path setting names,
// relative to the root, else the workspace's build/bober if there is one, as in the bober repo (rebuild it with
// build/bober run -release src/bober.bob help after editing the compiler), else the bober on the PATH. Reload the window
// after changing either.
const { existsSync } = require("fs")
const { delimiter, join, resolve } = require("path")
const { window, workspace } = require("vscode")
const { LanguageClient } = require("vscode-languageclient/node")

let client

exports.activate = () => {
	const folder = workspace.workspaceFolders?.[0]
	if (!folder) {
		return
	}
	const root = folder.uri.fsPath
	const set = workspace.getConfiguration("bober", folder).get("path")
	const path = (process.env.PATH ?? "").split(delimiter).filter(d => d != "").map(d => join(d, "bober"))
	const bober = (set ? [resolve(root, set)] : [join(root, "build/bober"), ...path]).find(f => existsSync(f))
	const tried = set ? `${resolve(root, set)}, which bober.path names` : `${join(root, "build/bober")} or bober on the PATH`
	if (!bober) {
		window.showErrorMessage(`bober: no language server, as there is no ${tried}`)
		return
	}
	const server = { command: bober, args: ["lsp"], options: { cwd: root } }
	client = new LanguageClient("bober", "bober", server, { documentSelector: [{ language: "bober" }] })
	client.start()
}

exports.deactivate = () => client?.stop()
