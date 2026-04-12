const VALID_SAMPLE = `memory RAM {
    base  = 0x20000000;
    size  = 131072;
    type  = "rw";
}

memory ROM {
    base  = 0x08000000;
    size  = 524288;
    type  = "r";
    alias = "FLASH";
}

memory PERIPH {
    base  = 0x40000000;
    size  = 4096;
    type  = "rw";
}`;

const INVALID_SAMPLE = `memory CACHE {
    base  = 0x10000000;
    size  = 0;
}

memory BAD_TYPE {
    base  = 0x30000000;
    size  = 4096;
    type  = "rx";
}

memory RAM {
    base  = 0x20000000;
    size  = 4096;
    type  = "rw";
}

memory RAM {
    base  = 0x20010000;
    size  = 4096;
    type  = "rw";
}

memory OVERLAP {
    base  = 0x20000800;
    size  = 4096;
    type  = "rw";
}`;

const API_BASE = window.MDL_API_BASE || "";

const sourceInput = document.getElementById("source-input");
const runButton = document.getElementById("run-analysis");
const loadValidButton = document.getElementById("load-valid");
const loadInvalidButton = document.getElementById("load-invalid");

const tokenCount = document.getElementById("token-count");
const blockCount = document.getElementById("block-count");
const issueCount = document.getElementById("issue-count");
const finalBadge = document.getElementById("final-badge");
const statusGrid = document.getElementById("status-grid");
const summaryText = document.getElementById("summary-text");

const tokenStream = document.getElementById("token-stream");
const parseEvents = document.getElementById("parse-events");
const astView = document.getElementById("ast-view");
const diagnosticList = document.getElementById("diagnostic-list");

sourceInput.value = VALID_SAMPLE;

loadValidButton.addEventListener("click", () => {
  sourceInput.value = VALID_SAMPLE;
});

loadInvalidButton.addEventListener("click", () => {
  sourceInput.value = INVALID_SAMPLE;
});

runButton.addEventListener("click", async () => {
  runButton.disabled = true;
  runButton.textContent = "Analyzing...";
  summaryText.textContent = "Compiler is walking through the pipeline...";

  try {
    const response = await fetch(`${API_BASE}/api/analyze`, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ source: sourceInput.value, name: "portfolio-demo.mdl" }),
    });

    if (!response.ok) {
      const fallback = await response.text();
      throw new Error(fallback || "Analysis request failed");
    }

    const report = await response.json();
    renderReport(report);
  } catch (error) {
    finalBadge.className = "badge failure";
    finalBadge.textContent = "Request failed";
    summaryText.textContent = error.message;
  } finally {
    runButton.disabled = false;
    runButton.textContent = "Analyze pipeline";
  }
});

function renderReport(report) {
  const diagnostics = report.diagnostics || [];
  const hasErrors = diagnostics.some((entry) => entry.severity === "error");
  const blocks = report.ast?.blocks || [];

  tokenCount.textContent = String((report.tokens || []).length);
  blockCount.textContent = String(blocks.length);
  issueCount.textContent = String(diagnostics.length);

  finalBadge.className = `badge ${hasErrors ? "failure" : "success"}`;
  finalBadge.textContent = hasErrors ? "Validation failed" : "Validation passed";

  renderStatusCards(report.status || {});
  renderTokens(report.tokens || []);
  renderParseEvents(report.parseEvents || []);
  renderAst(blocks);
  renderDiagnostics(diagnostics, hasErrors);

  const tokenStatus = report.status?.tokenization ? "tokenized" : "tokenized with issues";
  const parseStatus = report.status?.parsing ? "parsed into an AST" : "stopped in parsing";
  const semanticStatus = report.status?.semantic ? "passed semantic validation" : "found semantic violations";
  summaryText.textContent = `Source was ${tokenStatus}, ${parseStatus}, and ${semanticStatus}.`;
}

function renderStatusCards(status) {
  const cards = [
    ["Tokenization", status.tokenization, "Flex-style scanning into terminal symbols"],
    ["Parsing", status.parsing, "Bison grammar reductions building structure"],
    ["Semantic", status.semantic, "Rule checks over the constructed AST"],
  ];

  statusGrid.innerHTML = cards
    .map(
      ([label, ok, description]) => `
        <div class="status-card ${ok ? "ok" : "fail"}">
          <span>${label}</span>
          <strong>${ok ? "Clear" : "Needs attention"}</strong>
          <span>${description}</span>
        </div>
      `
    )
    .join("");
}

function renderTokens(tokens) {
  if (!tokens.length) {
    tokenStream.className = "token-stream empty";
    tokenStream.textContent = "No tokens produced.";
    return;
  }

  tokenStream.className = "token-stream";
  tokenStream.innerHTML = tokens
    .map(
      (token) => `
        <div class="token">
          <span class="token-type">${escapeHtml(token.type)}</span>
          <span class="token-lexeme">${escapeHtml(token.lexeme)}</span>
          <span class="line-chip">line ${token.line}</span>
        </div>
      `
    )
    .join("");
}

function renderParseEvents(events) {
  if (!events.length) {
    parseEvents.className = "event-list empty";
    parseEvents.textContent = "No reductions recorded.";
    return;
  }

  parseEvents.className = "event-list";
  parseEvents.innerHTML = events
    .map(
      (event) => `
        <div class="event">
          <span class="event-rule">${escapeHtml(event.rule)}</span>
          <div class="event-summary">${escapeHtml(event.summary)}</div>
          <div class="line-chip">line ${event.line}</div>
        </div>
      `
    )
    .join("");
}

function renderAst(blocks) {
  if (!blocks.length) {
    astView.className = "tree empty";
    astView.textContent = "No AST available.";
    return;
  }

  astView.className = "tree";
  astView.innerHTML = blocks
    .map(
      (block) => `
        <div class="tree-block">
          <span class="tree-label">memory ${escapeHtml(block.name)} · line ${block.line}</span>
          <div class="tree-props">
            ${(block.properties || [])
              .map(
                (prop) => `
                  <div class="tree-prop">
                    <span class="tree-label">${escapeHtml(prop.kind)} = ${escapeHtml(
                      String(prop.value)
                    )}</span>
                    <div class="line-chip">line ${prop.line} · ${escapeHtml(prop.valueType)}</div>
                  </div>
                `
              )
              .join("")}
          </div>
        </div>
      `
    )
    .join("");
}

function renderDiagnostics(diagnostics, hasErrors) {
  if (!diagnostics.length) {
    diagnosticList.className = "diagnostic-list";
    diagnosticList.innerHTML = `
      <div class="diagnostic ok">
        <div class="diagnostic-meta">
          <span>semantic</span>
          <span>clear</span>
        </div>
        <div class="diagnostic-message">${
          hasErrors ? "No extra diagnostics available." : "No violations detected."
        }</div>
      </div>
    `;
    return;
  }

  diagnosticList.className = "diagnostic-list";
  diagnosticList.innerHTML = diagnostics
    .map(
      (diagnostic) => `
        <div class="diagnostic ${escapeHtml(diagnostic.severity)}">
          <div class="diagnostic-meta">
            <span>${escapeHtml(diagnostic.stage)}</span>
            <span>${escapeHtml(diagnostic.severity)}</span>
            <span>line ${diagnostic.line || "?"}</span>
            ${diagnostic.block ? `<span>${escapeHtml(diagnostic.block)}</span>` : ""}
          </div>
          <div class="diagnostic-message">${escapeHtml(diagnostic.message)}</div>
        </div>
      `
    )
    .join("");
}

function escapeHtml(value) {
  return value
    .replaceAll("&", "&amp;")
    .replaceAll("<", "&lt;")
    .replaceAll(">", "&gt;")
    .replaceAll('"', "&quot;");
}
