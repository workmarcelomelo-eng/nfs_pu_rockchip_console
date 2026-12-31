# The online server alone (web/online/standalone.mjs): plain Node, no packages.
FROM node:22-alpine
COPY online/ /app/online/
RUN mkdir -p /state && chown node:node /state
USER node
WORKDIR /app
# the shell form is not used: node has to get SIGTERM itself, it keeps the rooms for the next start then
CMD ["node", "online/standalone.mjs", "--port", "9450", "--host", "127.0.0.1", "--data", "/data", "--cars", "/data/cars.json", "--logs", "/state"]
