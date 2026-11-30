# FPGC

![FPGC Logo](Website/static/images/logo.png)

More information about the project can be found on the [FPGC Website](https://fpgc.bartpleiter.com/)

## Current state

Currently doing a large refactor without changing main functionality, trying to simplify and clean up the codebase, going over all modules again. For this, the previous repo [FPGC-reference](https://github.com/bartpleiter/FPGC-reference) is used for reference and validation.

For the latest updates, see the [FPGC Blog](https://fpgc.bartpleiter.com/blog/)

## Quick start

All project tasks should be run using the `fpgc` tool from the repository root:

```bash
# Setup
git submodule update --init  # fetch all subrepositories if you did not clone with --recurse-submodules
uv sync                      # install dependencies
source .venv/bin/activate    # activate the virtual environment

# Usage
fpgc -h                      # list all commands
```

Please refer to the [FPGC Documentation](https://fpgc.bartpleiter.com/) for further details.
