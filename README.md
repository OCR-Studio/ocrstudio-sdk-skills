# OCR Studio SDK - agent skills

An [Agent Skills](https://agentskills.io) package that teaches AI coding agents how to integrate the
**OCR Studio SDK**  into a customer's application or infrastructure, on any supported platform and 
binding.

The skill (`skills/ocrstudio-sdk/`) covers the object model, session activation, per-language and per-platform setup,
results, deployment, security and troubleshooting, plus smoke tests.

| Tool | Recommended install | Manual location (project) |
|---|---|---|
| Claude Code | Plugin marketplace | `.claude/skills/` |
| OpenAI Codex | Plugin marketplace | `.agents/skills/` |
| GitHub Copilot | `gh skill install` | `.github/skills/`, `.claude/skills/` or `.agents/skills/` |
| Cursor | `npx skills add` | `.cursor/skills/`, `.agents/skills/` or `.claude/skills/` |
| Other agents | `npx skills add` | see the agent's documentation |

## Install

### Claude Code

```
/plugin marketplace add OCR-Studio/ocrstudio-sdk-skills
/plugin install ocrstudio-sdk@ocrstudio
```

The same from a shell: `claude plugin marketplace add OCR-Studio/ocrstudio-sdk-skills`, then
`claude plugin install ocrstudio-sdk@ocrstudio`. Start a new session afterwards. The skill loads automatically when a
task mentions OCR Studio; you can also call it explicitly as `/ocrstudio-sdk`.

- Pin a version: `/plugin marketplace add OCR-Studio/ocrstudio-sdk-skills@v1.0.0`
- Update: `/plugin marketplace update ocrstudio`
- Teams: add the marketplace to the project's `.claude/settings.json` (`extraKnownMarketplaces`) so every developer
  is offered the plugin.

### OpenAI Codex

```
codex plugin marketplace add OCR-Studio/ocrstudio-sdk-skills
```

Then install **OCR Studio SDK** from Codex's plugin directory. Pin a version with `--ref v1.0.0`; update with
`codex plugin marketplace upgrade ocrstudio`. Without plugins, copy the skill folder into `.agents/skills/` (project)
or `~/.agents/skills/` (personal) - see [Manual install](#manual-install).

### GitHub Copilot

With GitHub CLI 2.90.0 or later (`gh skill` is in public preview):

```
gh skill install OCR-Studio/ocrstudio-sdk-skills ocrstudio-sdk
```

This installs for Copilot in the current project. Add `--scope user` to install for all your projects, or `--agent`
to install for another agent host. Pin a version with `ocrstudio-sdk@v1.0.0`; update with `gh skill update ocrstudio-sdk`.
The skill then works in Copilot CLI, the Copilot cloud agent and agent mode in VS Code, Visual Studio and JetBrains
IDEs (support depends on the IDE version).

### Cursor

Cursor discovers skills from folders, so install with the `skills` CLI (below) or copy the folder manually:

```
npx skills add OCR-Studio/ocrstudio-sdk-skills --skill ocrstudio-sdk -a cursor
```

### Any agent: the `skills` CLI

The open-source [`skills` CLI](https://github.com/vercel-labs/skills) installs into Claude Code, Codex, Copilot,
Cursor and many other agents in one step:

```
npx skills add OCR-Studio/ocrstudio-sdk-skills --skill ocrstudio-sdk -a claude-code -a codex -a github-copilot -a cursor
```

Without `-a` it detects the installed agents and asks. Add `-g` to install for your user instead of the current
project. Update with `npx skills update`.

### Manual install

Download the source code of this repository: **Code → Download ZIP** on GitHub, or the source code archive of a tagged
version, or `git clone`. Then copy the `skills/ocrstudio-sdk/` folder into one of these folders:

| Tool | Project (commit it to share with the team) | Personal (all your projects) |
|---|---|---|
| Claude Code | `.claude/skills/ocrstudio-sdk/` | `~/.claude/skills/ocrstudio-sdk/` |
| OpenAI Codex | `.agents/skills/ocrstudio-sdk/` | `~/.agents/skills/ocrstudio-sdk/` |
| GitHub Copilot | `.github/skills/`, `.claude/skills/` or `.agents/skills/` + `ocrstudio-sdk/` | `~/.copilot/skills/ocrstudio-sdk/` |
| Cursor | `.cursor/skills/`, `.agents/skills/` or `.claude/skills/` + `ocrstudio-sdk/` | `~/.cursor/skills/ocrstudio-sdk/` |

Copilot and Cursor read several of these folders; if a tool lists the skill twice, keep only one copy.
To use the skill in claude.ai, zip the `ocrstudio-sdk/` folder and upload the ZIP as a skill.

After installing, start a new session and ask for example "Integrate the OCR Studio SDK into this service". The agent
should pick up the skill: it asks where the signature should come from, never prints it, and handles session activation.

## Repository layout

```
ocrstudio-sdk-skills/
├── skills/
│   └── ocrstudio-sdk/                  the skill - the only real content
│       ├── SKILL.md
│       ├── LICENSE.txt                 copy of LICENSE, travels with every installed copy
│       ├── references/
│       └── examples/
├── .claude-plugin/
│   ├── plugin.json                     Claude Code plugin manifest (package version)
│   └── marketplace.json                makes this repository a one-plugin Claude Code marketplace
├── plugin.json                         Codex plugin manifest (portable format; package version)
├── .agents/plugins/marketplace.json    Codex marketplace catalog
├── CHANGELOG.md
├── LICENSE
└── README.md
```

Claude Code and Codex both find the skill in `skills/<name>/SKILL.md` at the repository root, so the repository itself
is the plugin; `gh skill` and `npx skills` read the same folder.

## License

The skills may be copied and installed on your own machines and in your own projects, but not modified. The license
grants no rights to the OCR Studio SDK itself, which is governed by your license agreement with OCR Studio. See
[LICENSE](LICENSE).
