# Clawdmentine cloud add-on

A small Claude Code plugin for Claude's cloud sessions and projects. They run outside
your home, so they can't reach Clawdmentine directly. This leaves a state word in
[your own mailbox](../../mailbox/README.md), and he reads it there.

It sends a state such as `edit` or `done`, a random number for the chat, and your
mailbox key. Never your prompts, code, file names or project names. On your own
computer it does nothing, because local sessions already talk to him directly.

`python3` and `curl` are needed. Claude's cloud has both.
