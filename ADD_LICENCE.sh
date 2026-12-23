for f in *.c *.h *.inc; do [ -f "$f" ] && ! grep -q "Jonathan Sabourin" "$f" && { cat << 'EOF'
/*
 * Copyright (c) 2026 2027 [Jonathan Sabourin Prop. /  Next Level Labs (Canada Inc.) ]
 *.All Rights Reserved.
 *
 * Licensed under the Custom Non-Commercial & Civil Critical Infrastructure License.
 * Free use is strictly limited to personal hobbyists, accredited academic
 * institutions, and approved Civil Critical Infrastructure operators.
 *
 * Telecoms, 5G vendors, military/defense, general government, and commercial
 * entities require a separate paid commercial license.
 *
 * See the LICENSE file in the project root for full terms and disclaimers.
 */

EOF
cat "$f"; } > "$f.tmp" && mv "$f.tmp" "$f"; done
