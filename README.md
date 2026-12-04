# EdgeOps — Embedded Edge Device Management & Diagnostics Unit

EdgeOps is a customised embedded Linux platform built using the **Yocto Project Scarthgap 5.0 LTS**. It targets `qemuarm64` and provides system diagnostics, a REST API, a web dashboard, persistent storage, and systemd-based service management.

This repository contains the custom Yocto layer, `meta-edgeops`, used to build the EdgeOps distribution and image.

## Project Configuration

| Component | Configuration |
|---|---|
| Yocto release | Scarthgap 5.0 LTS |
| Custom layer | `meta-edgeops` |
| Target machine | `qemuarm64` |
| Distribution | `edgeops` |
| Init system | systemd |
| Image | `edgeops-image` |
| Application | C++17 EdgeOps diagnostics agent |
| Database | SQLite |
| Web interface | HTTP REST API and dashboard |

## Repository Structure

```text
meta-edgeops/
├── conf/
│   ├── layer.conf
│   └── distro/
│       └── edgeops.conf
├── recipes-apps/
│   └── edgeops-agent/
│       ├── edgeops-agent_1.1.bb
│       └── files/
│           ├── data.mount
│           ├── edgeops-agent.service
│           └── edgeops.conf
├── recipes-core/
│   ├── base-files/
│   ├── images/
│   │   └── edgeops-image.bb
│   └── packagegroups/
│       └── packagegroup-edgeops.bb
├── recipes-kernel/
│   └── linux/
│       ├── files/
│       │   └── edgeops.cfg
│       └── linux-yocto_%.bbappend
├── tests/
└── .github/
    └── workflows/
        └── ci.yml
```

## Implemented Assignments

### Build the Embedded Linux Platform

- Created and registered the custom `meta-edgeops` layer.
- Configured the `edgeops` distribution.
- Selected `qemuarm64` as the target machine.
- Configured systemd as the init system.
- Built and booted the initial Linux image using QEMU.

### Customise the Linux System

- Added a kernel configuration fragment through a `linux-yocto` append recipe.
- Enabled `CONFIG_IKCONFIG` and `CONFIG_IKCONFIG_PROC`.
- Verified kernel configuration availability through `/proc/config.gz`.
- Customised the root filesystem login banner using a `base-files` append recipe.

### Build the EdgeOps Application

- Developed a C++17 diagnostics agent.
- Implemented system metrics collection, service monitoring, threshold alarms, and diagnostic history.
- Added an HTTP REST API and web dashboard.
- Integrated SQLite for persistent diagnostic history.
- Created a BitBake recipe to cross-compile, package, and install the application.

### Integrate and Manage System Services

- Created a systemd service to start the diagnostics agent automatically.
- Configured automatic restart when the application fails.
- Added a systemd mount unit for a separate persistent data disk.
- Stored the SQLite database under `/data`.
- Verified service startup, restart behaviour, and database persistence across reboots.

### Create the Product Image

- Created `packagegroup-edgeops.bb` to group the packages required by the EdgeOps device.
- Created `edgeops-image.bb` to define the custom product image.
- Included the EdgeOps package group through `IMAGE_INSTALL`.
- Built the custom image and booted it in QEMU.
- Verified application installation, systemd service operation, REST API response, and dashboard accessibility.

## Application Capabilities

The EdgeOps diagnostics agent provides:

- CPU, memory, disk, and network monitoring.
- Configurable threshold-based alarms.
- systemd service-state monitoring.
- SQLite-backed diagnostic history.
- HTTP REST API on port `8080`.
- Browser-based dashboard.

## Build and Run

The build environment used for development is Ubuntu 22.04 LTS under WSL2.

After setting up the Yocto build environment and adding `meta-edgeops` to the build:

```bash
bitbake edgeops-image
```

The generated image is available under:

```text
tmp/deploy/images/qemuarm64/
```

Boot the image using QEMU through the Yocto `runqemu` tooling.

The dashboard and API can be accessed from the host when the QEMU network configuration forwards port `8080`:

```text
http://localhost:8080/
http://localhost:8080/api/status
```

## Validation

The completed work has been validated through image builds and QEMU runtime checks, including:

- Successful image build.
- Successful boot of the custom EdgeOps distribution.
- Application and web dashboard installation.
- Active and enabled systemd service.
- Successful REST API response.
- Persistent storage mounted at `/data`.

Automated validation tests and CI configuration are maintained under `tests/` and `.github/workflows/`.

### Application Package Management and Upgrade

- Configured the Yocto build to generate IPK packages using `package_ipk`.
- Set `PACKAGE_CLASSES = "package_ipk"` in the build configuration at `conf/local.conf`.
- Enabled `package-management` in the custom image.
- Built versioned EdgeOps Agent packages.
- Upgraded the installed application from version 1.0 to 1.1 using `opkg`, without reflashing the complete Linux image.
- Verified the upgraded application version through the REST API and dashboard.
- Preserved the existing SQLite database on the separate persistent `/data` filesystem.
- Verified monitored service failure detection, alarm generation, and recovery after restarting the service.
