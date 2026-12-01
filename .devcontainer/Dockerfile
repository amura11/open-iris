FROM espressif/idf:v5.3

# udev — required by the ESP-IDF VS Code extension to enumerate serial ports via udevadm.
# git, curl — general dev environment conveniences.
RUN apt-get update && apt-get install -y --no-install-recommends \
    udev \
    git \
    curl \
    && rm -rf /var/lib/apt/lists/*

# The component manager bundled with IDF 5.3 (1.5.x) cannot parse the
# dependency rules used by current LVGL releases on the component registry.
RUN /opt/esp/python_env/idf5.3_py3.10_env/bin/python -m pip install --no-cache-dir "idf-component-manager~=2.2"
