!(import! &self system)

!(assertEqual (get-type (system:cwd)) String)
!(assertEqual (system:has-args) False)
!(assertEqual (system:argc) 0)
!(assertEqual (system:args) ())
!(assertEqual (get-type (system:monotonic-ns)) Number)
