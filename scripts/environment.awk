# Emit only known constants, even for malformed or duplicate entries.
/^[[:space:]]*ENVIRONMENT([[:space:]=]|$)/ {
    count++
    if ($0 ~ /^[[:space:]]*ENVIRONMENT[[:space:]]*=[[:space:]]*DEV[[:space:]]*$/) mode = "DEV"
    if ($0 ~ /^[[:space:]]*ENVIRONMENT[[:space:]]*=[[:space:]]*PROD[[:space:]]*$/) mode = "PROD"
}
END { print (count == 0 ? "DEV" : count == 1 ? mode : "INVALID") }
