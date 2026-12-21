string(TIMESTAMP CURRENT_BUILD_DATE "%Y/%m/%d" UTC)
file(WRITE "${OUTPUT_FILE}" "#pragma once\n#define BUILD_DATE \"${CURRENT_BUILD_DATE}\"\n")
