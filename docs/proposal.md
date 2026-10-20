# Project Proposal

## Abstract

This project applies object-oriented design to a small simulation: a tank
driven from the terminal. The idea comes from an existing personal
electronics repository, where a two-track robot tank, its motor drivers, and
its controller are written as standalone Arduino-style sketches. Rather than
port that code, we model a simplified version of the tank as Python classes
(the tank, its motors, and its battery) and drive it through a keyboard-based
text user interface (TUI). The simulation runs in a single process on one
machine with no networking, which keeps the focus on clear class design,
inheritance, and testability.

## Revision note

The original proposal was to model the hardware components directly, and an
early design ran the controller and tank as two networked programs. We
narrowed the scope to a single-machine TUI simulator to keep the design
simple and easy to follow.
