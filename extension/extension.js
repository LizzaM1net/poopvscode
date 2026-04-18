// @ts-nocheck

const vscode = require('vscode');

let glowDecoration;
let timeout = undefined;
const fileSeeds = new Map();

function applyFullGlow(editor) {
  const doc = editor.document;

  const start = new vscode.Position(0, 0);
  const end = doc.lineAt(doc.lineCount - 1).range.end;

  const range = new vscode.Range(start, end);

  editor.setDecorations(glowDecoration, [range]);
}

function activate(context) {
	glowDecoration = vscode.window.createTextEditorDecorationType({
		// color: '#00FFFF',
		color: '#6B3A2A',
		fontWeight: 'bold',
		// "fake glow" (renderer-dependent)
		textDecoration: 'none; text-shadow: 0 0 6px #6B3A2A;'
	});

	if (vscode.window.activeTextEditor) {
		triggerUpdate(vscode.window.activeTextEditor);
	}

	context.subscriptions.push(
		vscode.window.onDidChangeActiveTextEditor(editor => {
			if (editor) triggerUpdate(editor);
		}),

		vscode.workspace.onDidChangeTextDocument(event => {
			const editor = vscode.window.activeTextEditor;
			if (editor && event.document === editor.document) {
				triggerUpdate(editor);
			}
		})
	);
}

function triggerUpdate(editor) {
	if (timeout) clearTimeout(timeout);
	// timeout = setTimeout(() => updateDecorations(editor), 120);
	applyFullGlow(editor);
}

function getSeed(document) {
	const key = document.uri.toString();

	if (!fileSeeds.has(key)) {
		// new random seed per open session
		const seed = Math.floor(Math.random() * 2 ** 32);
		fileSeeds.set(key, seed);
	}

	return fileSeeds.get(key);
}

function hash32(str) {
	let h = 2166136261;

	for (let i = 0; i < str.length; i++) {
		h ^= str.charCodeAt(i);
		h = Math.imul(h, 16777619);
	}

	return h >>> 0;
}

function shouldHighlight(word, seed, index) {
	const input = seed + '|' + word + '|' + index;
	const h = hash32(input);
	return hashToFloat(h) < 0.10; // 10%
}

function hashToFloat(hash) {
	return hash / 4294967295;
}

function updateDecorations(editor) {
	const seed = getSeed(editor.document);
	const ranges = findRanges(editor, seed);

	editor.setDecorations(glowDecoration, ranges);
}

function findRanges(editor, seed) {
	const ranges = [];

	const text = editor.document.getText();
	// const regex = /\b\w+\b/g;
	const regex = /\b.*\b/g;

	let match;
	let index = 0;

	while ((match = regex.exec(text))) {
		const word = match[0];

		if (shouldHighlight(word, seed, index)) {
			const start = editor.document.positionAt(match.index);
			const end = editor.document.positionAt(match.index + word.length);
			ranges.push(new vscode.Range(start, end));
		}

		index++;
	}

	return ranges;
}

function deactivate() {
	if (glowDecoration) {
        glowDecoration.dispose();
        glowDecoration = undefined;
    }
}

module.exports = {
	activate,
	deactivate
};