-- Of the accounts that came in for the first time each day, how many came back the next one.
WITH days AS (
  SELECT DISTINCT account_id, (at AT TIME ZONE 'America/Bogota')::date AS day FROM logins
), firsts AS (
  SELECT account_id, MIN(day) AS first FROM days GROUP BY account_id
)
SELECT f.first AS dia,
       COUNT(*) AS nuevas,
       COUNT(d.account_id) AS volvieron,
       ROUND(100.0 * COUNT(d.account_id) / COUNT(*)) AS porcentaje
FROM firsts f LEFT JOIN days d ON d.account_id = f.account_id AND d.day = f.first + 1
WHERE f.first < (NOW() AT TIME ZONE 'America/Bogota')::date - 1
GROUP BY f.first ORDER BY f.first DESC LIMIT 30;
