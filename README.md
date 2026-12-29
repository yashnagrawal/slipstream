# Project Slipstream
slipstream reads both clients with poll(), in one thread.
- Reasoning:
    - No locks
    - Easier to test and reproduce bugs
- Cost:
- Messages must be handled quickly
